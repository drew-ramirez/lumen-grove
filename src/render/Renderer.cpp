#include "render/Renderer.hpp"

#include "app/MaterialViewer.hpp"
#include "assets/AssetPaths.hpp"
#include "core/Logger.hpp"
#include "core/PathText.hpp"
#include "platform/SceneFileDialog.hpp"
#include "render/RenderGraph.hpp"
#include "scene/SceneSerializer.hpp"
#include "tools/GpuProfiler.hpp"
#include "vk/Commands.hpp"
#include "vk/DebugUtils.hpp"
#include "vk/Image.hpp"
#include "vk/Sync.hpp"
#include "vk/UploadContext.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>

#include <glm/common.hpp>
#include <glm/matrix.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace lg {
namespace {

void check_vk(VkResult result, const char* message)
{
    if (result != VK_SUCCESS) {
        throw std::runtime_error(message);
    }
}

VkFormat select_depth_format(VkPhysicalDevice physical_device)
{
    constexpr auto format = VK_FORMAT_D32_SFLOAT;
    constexpr auto features = VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT |
                              VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT;
    VkFormatProperties properties{};
    vkGetPhysicalDeviceFormatProperties(physical_device, format, &properties);
    if ((properties.optimalTilingFeatures & features) != features) {
        throw std::runtime_error(
            "D32_SFLOAT depth attachment and sampling support is required.");
    }
    return format;
}

[[nodiscard]] std::span<const std::byte>
camera_bytes(const CameraGpuData& camera_data)
{
    return std::as_bytes(std::span{&camera_data, 1});
}

[[nodiscard]] std::span<const std::byte>
lighting_bytes(const render::LightingGpuData& lighting_data)
{
    return std::as_bytes(std::span{&lighting_data, 1});
}

} // namespace

Renderer::Renderer(Window& window, RendererConfig config)
    : window_{window}, profile_validation_{config.validation_report != nullptr},
      context_{window,
               config.enable_validation,
               config.validation_options,
               config.validation_report},
      device_{context_}, gpu_profiler_{device_, frames_in_flight},
      allocator_{context_, device_},
      swapchain_{device_, context_, window.framebuffer_extent()},
      asset_manager_{device_, allocator_},
      pipeline_cache_{device_, vk::default_pipeline_cache_path()},
      depth_format_{select_depth_format(device_.physical_device())},
      triangle_pass_{
          device_, pipeline_cache_, swapchain_.format(), depth_format_},
      shadow_pass_{device_,
                   allocator_,
                   depth_format_,
                   config.shadow_resolution,
                   pipeline_cache_.handle()},
      skybox_pass_{device_,
                   allocator_,
                   render::hdr_scene_color_format,
                   depth_format_,
                   pipeline_cache_.handle()},
      tone_map_pass_{device_, swapchain_.format(), pipeline_cache_.handle()},
      bloom_pass_{device_,
                  allocator_,
                  swapchain_.extent(),
                  render::hdr_scene_color_format,
                  pipeline_cache_.handle()}
{
    try {
        if (config.scene_workspace) {
            workspace_.emplace();
        }
        spacetime_settings_ =
            spacetime::make_spacetime_demo_settings(config.spacetime_mode);
        if (config.playground_ui) {
            compute_image_pass_.emplace(device_,
                                        allocator_,
                                        swapchain_.extent(),
                                        pipeline_cache_.handle());
            particle_pass_.emplace(device_,
                                   allocator_,
                                   pipeline_cache_,
                                   render::hdr_scene_color_format,
                                   depth_format_);
        }
        material_viewer_assets_ = asset_manager_.load_material_viewer_assets();
        mesh_pass_.initialize(device_,
                              allocator_,
                              pipeline_cache_,
                              asset_manager_,
                              material_viewer_assets_,
                              render::hdr_scene_color_format,
                              depth_format_);
        shadow_pass_.initialize_masked(mesh_pass_.material_descriptor_layout(),
                                       pipeline_cache_.handle());
        (void)asset_manager_.register_pipeline("Triangle Pipeline");
        (void)asset_manager_.register_pipeline("Directional Shadow Pipeline");
        (void)asset_manager_.register_pipeline("Skybox Pipeline");
        (void)asset_manager_.register_pipeline("Mesh Opaque Pipeline");
        (void)asset_manager_.register_pipeline("Bloom Extract Pipeline");
        (void)asset_manager_.register_pipeline("Bloom Blur Pipeline");
        (void)asset_manager_.register_pipeline("Tone Map Pipeline");
        const auto presets = material_viewer_presets();
        if (!presets.empty()) {
            mesh_pass_.material_data() = presets.front().material;
            tone_map_settings_.exposure = presets.front().exposure;
        }
        create_depth_resources();
        create_hdr_resources();
        update_post_process_descriptors();
        create_frame_contexts();
        skybox_pass_.create_descriptors(frames_);
        if (config.scene_path) {
            load_scene(*config.scene_path);
        } else if (config.gltf_scene_path) {
            load_gltf_scene(*config.gltf_scene_path);
        } else {
            scene_handle_ = asset_manager_.add_scene(
                "Material Viewer Scene",
                create_material_viewer_scene(material_viewer_assets_.meshes),
                material_viewer_preset_path());
            (void)mesh_pass_.replace_descriptors(frames_,
                                                 prepare_mesh_descriptors({}));
        }
        create_swapchain_sync();
        imgui_layer_ =
            std::make_unique<render::ImGuiLayer>(render::ImGuiLayerCreateInfo{
                .window = window_.native_handle(),
                .instance = context_.instance(),
                .physical_device = device_.physical_device(),
                .device = device_.logical_device(),
                .queue_family = device_.queue_families().graphics,
                .queue = device_.graphics_queue(),
                .color_format = swapchain_.format(),
                .min_image_count = frames_in_flight,
                .image_count =
                    static_cast<std::uint32_t>(swapchain_.image_count()),
                .playground_ui = config.playground_ui,
            });
        imgui_layer_->set_shadow_debug_image(shadow_pass_.sampler(),
                                             shadow_pass_.depth_view(),
                                             shadow_pass_.descriptor_layout());
        if (compute_image_pass_) {
            imgui_layer_->set_compute_debug_image(
                compute_image_pass_->sampler(),
                compute_image_pass_->image_view(),
                compute_image_pass_->descriptor_layout());
        }
        prepare_spacetime_pass();
        if (config.spacetime_mode == spacetime::SpacetimeDemoMode::blackhole) {
            spacetime_settings_ = spacetime_black_hole_preset_.settings;
            if (!scene_assets_.bundle.is_valid()) {
                camera_.position = spacetime_black_hole_preset_.camera_position;
                previous_camera_ = camera_;
                tone_map_settings_.exposure =
                    spacetime_black_hole_preset_.exposure;
            }
            bloom_settings_.intensity =
                spacetime_black_hole_preset_.bloom_intensity;
        }
        update_post_process_descriptors();
        const auto extent = swapchain_.extent();
        log().info("Renderer initialized at {}x{} with {} swapchain images, "
                   "Vulkan format {}, and HDR format {}.",
                   extent.width,
                   extent.height,
                   swapchain_.image_count(),
                   static_cast<int>(swapchain_.format()),
                   static_cast<int>(render::hdr_scene_color_format));
    } catch (...) {
        wait_idle();
        imgui_layer_.reset();
        destroy_swapchain_sync();
        destroy_frame_contexts();
        depth_image_ = vk::Image{};
        hdr_color_image_ = vk::Image{};
        spacetime_scene_color_image_ = vk::Image{};
        throw;
    }
}

Renderer::~Renderer()
{
    wait_idle();
    deferred_deletions_.collect(last_submission_);
    destroy_frame_contexts();
    destroy_swapchain_sync();
}

void Renderer::load_gltf_scene(const std::filesystem::path& path)
{
    activate_scene(asset_manager_.load_gltf_scene_assets(path), path, "glTF");
}

void Renderer::load_scene(const std::filesystem::path& path)
{
    activate_scene(
        asset_manager_.load_scene_assets(path, material_viewer_assets_.meshes),
        path,
        "authored");
}

void Renderer::activate_scene(assets::GltfSceneAssets candidate,
                              const std::filesystem::path& path,
                              std::string_view source,
                              SceneActivation activation)
{
    const bool start_simulation = activation == SceneActivation::play ||
                                  activation == SceneActivation::transition;
    const bool retain_edit_scene = activation == SceneActivation::transition &&
                                   workspace_ && workspace_->edit_snapshot &&
                                   !workspace_->retained_edit_assets;
    const double scene_time = workspace_ ? 0.0 : simulation_seconds_;
    physics::PhysicsWorld next_physics;
    audio::AudioWorld next_audio;
    gameplay::RoomGameplay next_gameplay;
    std::vector<glm::mat4> next_audio_matrices;
    std::filesystem::path next_scene_path;
    std::string display_path;
    bool audio_stopped = false;
    try {
        next_scene_path = std::filesystem::absolute(path).lexically_normal();
        display_path = path_utf8(next_scene_path);
        const auto* next_scene = asset_manager_.scene(candidate.scene);
        if (next_scene == nullptr) {
            throw std::runtime_error("Cannot activate an invalid scene.");
        }
        if (start_simulation) {
            next_gameplay = gameplay::RoomGameplay{*next_scene};
            next_physics = physics::PhysicsWorld{*next_scene, scene_time};
            next_audio = audio::AudioWorld{*next_scene, next_scene_path};
        }
        if (next_audio.voice_count() != 0) {
            const auto poses = next_physics.transforms(1.0);
            next_audio_matrices = next_scene->world_matrices(scene_time, poses);
        }
        auto descriptors = prepare_mesh_descriptors(candidate.materials);
        std::shared_ptr<passes::MeshPass::Descriptors> retired;
        if (last_submission_ > completed_submission_) {
            retired = std::make_shared<passes::MeshPass::Descriptors>();
            deferred_deletions_.retire(
                last_submission_, [retired]() mutable { retired.reset(); });
        }
        audio_.stop();
        audio_stopped = true;
        if (!retain_edit_scene) {
            if (scene_assets_.bundle.is_valid()) {
                (void)asset_manager_.unload_bundle(scene_assets_.bundle,
                                                   deferred_deletions_,
                                                   retired ? last_submission_
                                                           : 0U);
            } else {
                asset_manager_.destroy(scene_handle_);
            }
        }
        auto previous =
            mesh_pass_.replace_descriptors(frames_, std::move(descriptors));
        if (retired) {
            *retired = std::move(previous);
        }
    } catch (...) {
        next_audio = audio::AudioWorld{};
        if (activation != SceneActivation::restore_edit) {
            if (candidate.bundle.is_valid()) {
                (void)asset_manager_.unload_bundle(
                    candidate.bundle, deferred_deletions_, 0);
            } else {
                asset_manager_.destroy(candidate.scene);
            }
        }
        if (audio_stopped) {
            audio_.start();
        }
        throw;
    }

    scene_handle_ = candidate.scene;
    if (imgui_layer_) {
        imgui_layer_->on_scene_replaced();
    }
    if (retain_edit_scene) {
        workspace_->retained_edit_assets.emplace(std::move(scene_assets_));
    }
    scene_assets_ = std::move(candidate);
    scene_path_ = std::move(next_scene_path);
    pending_scene_exit_.reset();
    scene_exit_error_.clear();
    simulation_seconds_ = scene_time;
    physics_ = std::move(next_physics);
    audio_ = std::move(next_audio);
    gameplay_ = std::move(next_gameplay);
    particle_settings_.preview_enabled = false;
    frame_camera_to_scene(scene_assets_.stats.bounds_sphere);
    const auto player = physics_.player_position();
    if (player) {
        follow_player(*player);
        previous_camera_ = camera_;
    }
    if (const auto exposure = active_scene().metadata().exposure) {
        tone_map_settings_.exposure = *exposure;
    }
    for (const auto& warning : scene_assets_.warnings) {
        log().warn("{} scene: {}", source, warning);
    }
    log().info("Loaded {} scene '{}' with {} primitive(s), {} material(s), "
               "and {} texture reference(s).",
               source,
               display_path,
               scene_assets_.stats.primitive_count,
               scene_assets_.stats.material_count,
               scene_assets_.stats.texture_count);
    start_scene_audio(next_audio_matrices);
}

void Renderer::start_scene_audio(std::span<const glm::mat4> matrices)
{
    if (audio_.voice_count() == 0) {
        return;
    }
    const auto player = physics_.player_position();
    const auto basis = camera_basis(camera_);
    const auto listener =
        player ? *player + glm::vec3{0.0F, 0.5F, 0.0F} : camera_.position;
    audio_.update(matrices, listener, basis.forward, basis.up);
    audio_.start();
}

void Renderer::open_workspace_scene(const std::filesystem::path& path,
                                    render::WorkspaceMode mode)
{
    auto source = std::filesystem::absolute(path).lexically_normal();
    auto label = path_utf8(source.filename());
    activate_scene(asset_manager_.load_scene_assets(
                       source, material_viewer_assets_.meshes),
                   source,
                   "authored",
                   mode == render::WorkspaceMode::playing
                       ? SceneActivation::play
                       : SceneActivation::edit);
    workspace_->source = std::move(source);
    workspace_->label = std::move(label);
    workspace_->mode = mode;
    workspace_->status.clear();
    workspace_->unsaved = false;
    workspace_->edit_snapshot.reset();
    spacetime_settings_ = {};
}

void Renderer::play_workspace_scene()
{
    auto snapshot = active_scene();
    gameplay::RoomGameplay next_gameplay{snapshot};
    physics::PhysicsWorld next_physics{snapshot, 0.0};
    audio::AudioWorld next_audio{snapshot, workspace_->source};
    const auto matrices =
        next_audio.voice_count() != 0
            ? snapshot.world_matrices(0.0, next_physics.transforms(1.0))
            : std::vector<glm::mat4>{};
    workspace_->edit_snapshot.emplace(std::move(snapshot));
    workspace_->edit_camera = camera_;
    simulation_seconds_ = 0.0;
    physics_ = std::move(next_physics);
    audio_ = std::move(next_audio);
    gameplay_ = std::move(next_gameplay);
    scene_exit_error_.clear();
    if (const auto player = physics_.player_position()) {
        follow_player(*player);
    }
    previous_camera_ = camera_;
    workspace_->mode = render::WorkspaceMode::playing;
    start_scene_audio(matrices);
    log().info("Playing scene '{}'.", path_utf8(workspace_->source));
}

void Renderer::stop_workspace_scene()
{
    if (workspace_->retained_edit_assets) {
        activate_scene(*workspace_->retained_edit_assets,
                       workspace_->source,
                       "authored",
                       SceneActivation::restore_edit);
        workspace_->retained_edit_assets.reset();
    }
    audio_.stop();
    audio_ = audio::AudioWorld{};
    physics_ = physics::PhysicsWorld{};
    gameplay_ = gameplay::RoomGameplay{};
    pending_scene_exit_.reset();
    scene_exit_error_.clear();
    simulation_seconds_ = 0.0;
    if (workspace_->edit_snapshot) {
        active_scene() = std::move(*workspace_->edit_snapshot);
        workspace_->edit_snapshot.reset();
        camera_ = workspace_->edit_camera;
        previous_camera_ = camera_;
        workspace_->mode = render::WorkspaceMode::editing;
    } else {
        workspace_->mode = render::WorkspaceMode::welcome;
    }
}

void Renderer::open_workspace_demos()
{
    const auto path = material_viewer_preset_path();
    assets::GltfSceneAssets candidate{
        .scene = asset_manager_.add_scene(
            "Material Viewer Scene",
            create_material_viewer_scene(material_viewer_assets_.meshes),
            path),
    };
    activate_scene(
        std::move(candidate), path, "Material Viewer", SceneActivation::edit);
    camera_ = Camera{};
    previous_camera_ = camera_;
    camera_controller_ = CameraController{};
    workspace_->mode = render::WorkspaceMode::demos;
}

void Renderer::choose_exit_destination(scene::EntityId id)
{
    auto* entity = active_scene().renderable(id);
    if (!entity || !entity->gameplay.scene_exit) {
        return;
    }
    auto& destination = entity->gameplay.scene_exit->scene;
    const auto directory = workspace_->source.parent_path();
    const auto picked =
        pick_scene_file(window_.native_handle(),
                        SceneFileDialogMode::choose_destination,
                        (directory / destination).lexically_normal());
    if (!picked) {
        return;
    }

    const auto target = std::filesystem::absolute(*picked).lexically_normal();
    assets::validate_scene_file_assets(target, material_viewer_assets_.meshes);
    std::error_code error;
    auto relative = std::filesystem::relative(target, directory, error);
    auto path = error || relative.empty() ? target : std::move(relative);
    if (path != destination) {
        destination = std::move(path);
        workspace_->unsaved = true;
        workspace_->status.clear();
    }
}

bool Renderer::handle_workspace_escape() noexcept
{
    if (!workspace_ || workspace_->mode == render::WorkspaceMode::welcome) {
        return false;
    }
    if (workspace_->mode == render::WorkspaceMode::playing) {
        workspace_->pending = render::WorkspaceAction::stop;
    }
    return true;
}

bool Renderer::process_workspace_action()
{
    if (!workspace_ || !workspace_->pending) {
        return false;
    }
    const auto action = *std::exchange(workspace_->pending, std::nullopt);
    workspace_->error.clear();
    using render::WorkspaceAction;
    using render::WorkspaceMode;
    try {
        switch (action) {
        case WorkspaceAction::play_sample:
            open_workspace_scene(assets::playable_room_path(),
                                 WorkspaceMode::playing);
            break;
        case WorkspaceAction::edit_sample:
            open_workspace_scene(assets::playable_room_path(),
                                 WorkspaceMode::editing);
            break;
        case WorkspaceAction::open_scene:
            if (const auto path = pick_scene_file(window_.native_handle(),
                                                  SceneFileDialogMode::open)) {
                open_workspace_scene(*path, WorkspaceMode::editing);
            }
            break;
        case WorkspaceAction::save_copy:
            if (const auto path =
                    pick_scene_file(window_.native_handle(),
                                    SceneFileDialogMode::save_copy,
                                    workspace_->source)) {
                scene::save_scene_copy(active_scene(),
                                       material_viewer_assets_.meshes,
                                       workspace_->source,
                                       *path);
                workspace_->status = "Saved " + path_utf8(path->filename());
                workspace_->unsaved = false;
                log().info("Saved scene copy '{}'.", path_utf8(*path));
            }
            break;
        case WorkspaceAction::choose_exit_scene:
            choose_exit_destination(imgui_layer_->workspace_selection());
            break;
        case WorkspaceAction::play:
            play_workspace_scene();
            break;
        case WorkspaceAction::stop:
            stop_workspace_scene();
            break;
        case WorkspaceAction::welcome:
            workspace_->mode = WorkspaceMode::welcome;
            workspace_->status.clear();
            workspace_->unsaved = false;
            spacetime_settings_ = {};
            break;
        case WorkspaceAction::demos:
            open_workspace_demos();
            break;
        case WorkspaceAction::open_rendering:
            imgui_layer_->open_rendering();
            break;
        case WorkspaceAction::show_spacetime: {
            const auto previous = spacetime_settings_;
            spacetime_settings_ = spacetime::make_spacetime_demo_settings(
                spacetime::SpacetimeDemoMode::blackhole);
            try {
                prepare_spacetime_pass();
            } catch (...) {
                spacetime_settings_ = previous;
                throw;
            }
            spacetime_settings_ = spacetime_black_hole_preset_.settings;
            camera_.position = spacetime_black_hole_preset_.camera_position;
            previous_camera_ = camera_;
            tone_map_settings_.exposure = spacetime_black_hole_preset_.exposure;
            bloom_settings_.intensity =
                spacetime_black_hole_preset_.bloom_intensity;
            break;
        }
        }
    } catch (const std::exception& error) {
        workspace_->error = error.what();
        log().warn("Scene workspace: {}", workspace_->error);
    }
    return true;
}

passes::MeshPass::Descriptors Renderer::prepare_mesh_descriptors(
    std::span<const render::MaterialHandle> scene_materials) const
{
    return mesh_pass_.prepare_descriptors(frames_,
                                          scene_materials,
                                          shadow_pass_.sampler(),
                                          shadow_pass_.depth_view(),
                                          shadow_pass_.descriptor_layout(),
                                          skybox_pass_.lighting());
}

bool Renderer::process_scene_transition()
{
    if (!pending_scene_exit_) {
        return false;
    }
    const auto target = std::move(*pending_scene_exit_);
    pending_scene_exit_.reset();
    try {
        const auto path =
            (scene_path_.parent_path() / target).lexically_normal();
        activate_scene(asset_manager_.load_scene_assets(
                           path, material_viewer_assets_.meshes),
                       path,
                       "authored",
                       SceneActivation::transition);
    } catch (const std::exception& error) {
        scene_exit_error_ = "Could not enter the next room.";
        log().warn("Scene exit '{}': {}", path_utf8(target), error.what());
    }
    return true;
}

void Renderer::fixed_update(double timestep, const InputTick& input)
{
    if (!std::isfinite(timestep) || timestep <= 0.0) {
        throw std::invalid_argument(
            "Fixed tick duration must be finite and positive.");
    }
    if (pending_scene_exit_) {
        return;
    }
    previous_camera_ = camera_;
    if (workspace_ && workspace_->mode == render::WorkspaceMode::welcome) {
        return;
    }
    if (workspace_ && workspace_->mode == render::WorkspaceMode::editing) {
        update_camera(timestep, input);
        return;
    }
    simulation_seconds_ += timestep;
    advance_nbody(timestep);
    glm::vec2 movement{};
    const auto previous_player = physics_.player_position();
    const bool game_input = previous_player && !imgui_layer_->wants_keyboard();
    if (game_input) {
        movement = {
            static_cast<float>(input.is_key_down(Key::d)) -
                static_cast<float>(input.is_key_down(Key::a)),
            static_cast<float>(input.is_key_down(Key::s)) -
                static_cast<float>(input.is_key_down(Key::w)),
        };
    }
    auto& scene = active_scene();
    gameplay_.prepare_tick(scene,
                           simulation_seconds_,
                           timestep,
                           previous_player,
                           game_input && input.key_pressed(Key::e));
    physics_.step(scene, simulation_seconds_, timestep, movement);
    const auto player = physics_.player_position();
    if (player) {
        follow_player(*player);
    } else {
        update_camera(timestep, input);
    }
    if (audio_.voice_count() != 0) {
        const auto poses = physics_.transforms(1.0);
        const auto matrices = scene.world_matrices(simulation_seconds_, poses);
        const auto basis = camera_basis(camera_);
        const auto listener =
            player ? *player + glm::vec3{0.0F, 0.5F, 0.0F} : camera_.position;
        audio_.update(matrices, listener, basis.forward, basis.up);
        for (const auto entity : physics_.entered_triggers()) {
            if (const auto* sensor = scene.renderable(entity);
                sensor && audio_.play(entity)) {
                log().info("Played audio trigger '{}'.", sensor->name);
            }
        }
    }
    pending_scene_exit_ =
        gameplay_.entered_exit(scene, physics_.entered_triggers());
}

bool Renderer::draw_frame(double delta_seconds,
                          double elapsed_seconds,
                          std::optional<double> interpolation)
{
    if (window_.consume_framebuffer_resized()) {
        recreate_swapchain();
        return false;
    }

    auto& frame = frames_.at(current_frame_);
    const auto device = device_.logical_device();

    check_vk(vkWaitForFences(device,
                             1,
                             &frame.in_flight,
                             VK_TRUE,
                             std::numeric_limits<std::uint64_t>::max()),
             "Failed while waiting for a frame fence.");
    if (frame.submission_serial != 0) {
        if (auto profile = gpu_profiler_.read_completed_frame(current_frame_)) {
            gpu_profile_ = std::move(*profile);
        }
    }
    completed_submission_ =
        std::max(completed_submission_, frame.submission_serial);
    deferred_deletions_.collect(completed_submission_);
    allocator_.uploads().collect();

    std::uint32_t image_index = 0;
    const VkResult acquire_result =
        vkAcquireNextImageKHR(device,
                              swapchain_.handle(),
                              std::numeric_limits<std::uint64_t>::max(),
                              frame.image_available,
                              VK_NULL_HANDLE,
                              &image_index);

    if (acquire_result == VK_ERROR_OUT_OF_DATE_KHR) {
        recreate_swapchain();
        return false;
    }
    if (acquire_result != VK_SUCCESS && acquire_result != VK_SUBOPTIMAL_KHR) {
        throw std::runtime_error("Failed to acquire a swapchain image.");
    }

    check_vk(vkResetFences(device, 1, &frame.in_flight),
             "Failed to reset fence.");
    check_vk(vkResetCommandPool(device, frame.command_pool, 0),
             "Failed to reset command pool.");

    imgui_layer_->begin_frame();
    update_stats(delta_seconds);
    imgui_layer_->build_profiler_panel(stats_);
    imgui_layer_->build_assets_panel(asset_manager_);
    imgui_layer_->build_rendering_panel(tone_map_settings_,
                                        bloom_settings_,
                                        shadow_settings_,
                                        environment_settings_,
                                        path_trace_settings_,
                                        spacetime_settings_,
                                        scene_assets_.bundle.is_valid()
                                            ? nullptr
                                            : &mesh_pass_.material_data());
    auto& scene = active_scene();
    if (workspace_) {
        workspace_->pending =
            imgui_layer_->build_workspace(workspace_->mode,
                                          scene,
                                          workspace_->label,
                                          LG_BUILD_VERSION,
                                          workspace_->error,
                                          workspace_->status,
                                          workspace_->unsaved);
        if (imgui_layer_->consume_workspace_edit()) {
            workspace_->unsaved = true;
            workspace_->status.clear();
        }
    }
    if (physics_.player_position()) {
        imgui_layer_->build_player_controls(
            workspace_.has_value(),
            scene.metadata().name,
            gameplay_.nearby_switch(
                scene, simulation_seconds_, physics_.player_position()),
            scene_exit_error_);
    }
    imgui_layer_->build_playground_panel(
        compute_image_settings_, particle_settings_, simulation_controls_);
    path_trace_settings_.extent = rt::RaygenDebugExtent{
        .width = swapchain_.extent().width,
        .height = swapchain_.extent().height,
    };
    prepare_spacetime_pass();
    if (!interpolation) {
        advance_nbody(delta_seconds);
    }
    const bool spacetime_enabled =
        spacetime::is_spacetime_enabled(spacetime_settings_.mode);
    const bool path_trace_preview =
        path_trace_settings_.enabled && imgui_layer_->rendering_open();
    if (path_trace_preview && !path_trace_pass_) {
        path_trace_pass_.emplace(
            device_, allocator_, swapchain_.extent(), pipeline_cache_.handle());
        imgui_layer_->set_path_trace_debug_images(
            path_trace_pass_->sampler(),
            path_trace_pass_->raw_view(),
            path_trace_pass_->denoised_view(),
            path_trace_pass_->descriptor_layout());
    }
    if (path_trace_preview) {
        ++path_trace_settings_.frame_index;
        path_trace_settings_.accumulated_samples +=
            path_trace_settings_.samples_per_frame;
    } else {
        path_trace_settings_.accumulated_samples = 0U;
    }
    auto simulation_step = compute::make_simulation_step(simulation_controls_);
    if (particle_pass_ && particle_settings_.preview_enabled &&
        !spacetime_enabled) {
        particle_settings_.seed = simulation_step.seed;
        particle_pass_->prepare(particle_settings_,
                                simulation_step,
                                deferred_deletions_,
                                last_submission_);
    }
    const auto camera_data =
        update_camera_buffer(frame, delta_seconds, interpolation);
    const auto poses = physics_.transforms(interpolation.value_or(1.0));
    const double world_time =
        workspace_ ? simulation_seconds_ : elapsed_seconds;
    imgui_layer_->build_scene_panel(
        scene,
        camera_data,
        swapchain_.extent(),
        world_time,
        poses,
        !workspace_ || workspace_->mode != render::WorkspaceMode::editing);
    update_lighting_buffer(frame);
    const auto draws = scene.build_draw_packets(
        [this](render::MeshHandle handle) {
            return asset_manager_.mesh(handle);
        },
        world_time,
        poses);
    const auto shadow_data = update_shadow_buffer(frame, draws);
    mesh_pass_.upload_material_data();
    auto image_states = record_command_buffer(frame.command_buffer,
                                              image_index,
                                              frame,
                                              draws,
                                              shadow_data,
                                              camera_data,
                                              simulation_step,
                                              elapsed_seconds);

    // Chain both swapchain transitions to the semaphore operations.
    const auto swapchain_stage =
        render::access_stage(render::AccessKind::present);
    const VkSemaphoreSubmitInfo wait_semaphore{
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .pNext = nullptr,
        .semaphore = frame.image_available,
        .value = 0,
        .stageMask = swapchain_stage,
        .deviceIndex = 0,
    };
    const VkCommandBufferSubmitInfo command_buffer_info{
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
        .pNext = nullptr,
        .commandBuffer = frame.command_buffer,
        .deviceMask = 0,
    };
    const VkSemaphoreSubmitInfo signal_semaphore{
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .pNext = nullptr,
        .semaphore = image_render_finished_.at(image_index),
        .value = 0,
        .stageMask = swapchain_stage,
        .deviceIndex = 0,
    };
    const VkSubmitInfo2 submit_info{
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .pNext = nullptr,
        .flags = 0,
        .waitSemaphoreInfoCount = 1,
        .pWaitSemaphoreInfos = &wait_semaphore,
        .commandBufferInfoCount = 1,
        .pCommandBufferInfos = &command_buffer_info,
        .signalSemaphoreInfoCount = 1,
        .pSignalSemaphoreInfos = &signal_semaphore,
    };
    check_vk(vkQueueSubmit2(
                 device_.graphics_queue(), 1, &submit_info, frame.in_flight),
             "Failed to submit graphics work.");
    frame.submission_serial = ++last_submission_;
    image_states_ = std::move(image_states);

    const VkSwapchainKHR swapchain_handle = swapchain_.handle();
    const VkPresentInfoKHR present_info{
        .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
        .pNext = nullptr,
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &image_render_finished_.at(image_index),
        .swapchainCount = 1,
        .pSwapchains = &swapchain_handle,
        .pImageIndices = &image_index,
        .pResults = nullptr,
    };
    const VkResult present_result =
        vkQueuePresentKHR(device_.present_queue(), &present_info);

    const bool resized = window_.consume_framebuffer_resized();
    if (present_result == VK_ERROR_OUT_OF_DATE_KHR ||
        present_result == VK_SUBOPTIMAL_KHR || resized) {
        recreate_swapchain();
    } else if (present_result != VK_SUCCESS) {
        throw std::runtime_error("Failed to present a swapchain image.");
    }

    current_frame_ = (current_frame_ + 1) % frames_in_flight;
    return true;
}

void Renderer::wait_idle() const
{
    device_.wait_idle();
}

void Renderer::create_frame_contexts()
{
    const auto device = device_.logical_device();
    for (std::size_t index = 0; index < frames_.size(); ++index) {
        auto& frame = frames_[index];
        frame.command_pool =
            vk::create_command_pool(device, device_.queue_families().graphics);
        frame.command_buffer =
            vk::allocate_primary_command_buffer(device, frame.command_pool);
        frame.image_available = vk::create_binary_semaphore(device);
        frame.in_flight = vk::create_signaled_fence(device);

        const auto suffix = std::to_string(index);
        const auto camera_name = "Camera Uniform Buffer " + suffix;
        frame.camera_buffer = vk::Buffer{
            allocator_,
            vk::BufferCreateInfo{
                .size = sizeof(CameraGpuData),
                .usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                .memory_usage = VMA_MEMORY_USAGE_AUTO,
                .allocation_flags =
                    VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                    VMA_ALLOCATION_CREATE_MAPPED_BIT,
                .debug_name = camera_name,
            },
        };
        const auto lighting_name = "Lighting Uniform Buffer " + suffix;
        frame.lighting_buffer = vk::Buffer{
            allocator_,
            vk::BufferCreateInfo{
                .size = sizeof(render::LightingGpuData),
                .usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                .memory_usage = VMA_MEMORY_USAGE_AUTO,
                .allocation_flags =
                    VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                    VMA_ALLOCATION_CREATE_MAPPED_BIT,
                .debug_name = lighting_name,
            },
        };
        const auto shadow_name = "Shadow Uniform Buffer " + suffix;
        frame.shadow_buffer = vk::Buffer{
            allocator_,
            vk::BufferCreateInfo{
                .size = sizeof(render::ShadowGpuData),
                .usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                .memory_usage = VMA_MEMORY_USAGE_AUTO,
                .allocation_flags =
                    VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                    VMA_ALLOCATION_CREATE_MAPPED_BIT,
                .debug_name = shadow_name,
            },
        };

        vk::set_object_name(device,
                            VK_OBJECT_TYPE_COMMAND_POOL,
                            vk::object_handle(frame.command_pool),
                            "Frame Command Pool " + suffix);
        vk::set_object_name(device,
                            VK_OBJECT_TYPE_COMMAND_BUFFER,
                            vk::object_handle(frame.command_buffer),
                            "Frame Command Buffer " + suffix);
        vk::set_object_name(device,
                            VK_OBJECT_TYPE_SEMAPHORE,
                            vk::object_handle(frame.image_available),
                            "Image Available Semaphore " + suffix);
        vk::set_object_name(device,
                            VK_OBJECT_TYPE_FENCE,
                            vk::object_handle(frame.in_flight),
                            "Frame Fence " + suffix);
    }
}

void Renderer::create_depth_resources()
{
    depth_image_ = vk::Image{
        allocator_,
        vk::ImageCreateInfo{
            .extent = swapchain_.extent(),
            .format = depth_format_,
            .usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
            .aspect = VK_IMAGE_ASPECT_DEPTH_BIT,
            .memory_usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
            .debug_name = "Swapchain Depth Image",
        },
    };
}

void Renderer::create_hdr_resources()
{
    const auto desc = render::make_hdr_render_target_desc(swapchain_.extent());
    hdr_color_image_ = vk::Image{
        allocator_,
        vk::ImageCreateInfo{
            .extent = desc.extent,
            .format = desc.format,
            .usage = desc.usage,
            .aspect = VK_IMAGE_ASPECT_COLOR_BIT,
            .memory_usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
            .debug_name = "HDR Scene Color",
        },
    };
}

void Renderer::create_spacetime_target()
{
    const auto desc = render::make_hdr_render_target_desc(swapchain_.extent());
    spacetime_scene_color_image_ = vk::Image{
        allocator_,
        vk::ImageCreateInfo{
            .extent = desc.extent,
            .format = desc.format,
            .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                     VK_IMAGE_USAGE_SAMPLED_BIT,
            .aspect = VK_IMAGE_ASPECT_COLOR_BIT,
            .memory_usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
            .debug_name = "Spacetime Scene Source Color",
        },
    };
    spacetime_pass_->set_output(hdr_color_image_.view());
    spacetime_pass_->set_scene_source(spacetime_scene_color_image_.view());
}

void Renderer::prepare_spacetime_pass()
{
    const auto mode = spacetime_settings_.mode;
    if (!spacetime::is_spacetime_enabled(mode)) {
        return;
    }
    if (!spacetime_pass_) {
        spacetime_black_hole_preset_ =
            spacetime::load_spacetime_black_hole_preset(
                spacetime::spacetime_black_hole_preset_path());
        spacetime_pass_.emplace(
            device_, allocator_, frames_in_flight, pipeline_cache_.handle());
        create_spacetime_target();
    }
    if (mode == spacetime::SpacetimeDemoMode::nbody &&
        nbody_state_.bodies.empty()) {
        nbody_state_ = spacetime::make_nbody_preset("figure-eight");
    }
    if (mode == spacetime::SpacetimeDemoMode::neutron_star &&
        neutron_profile_.samples.empty()) {
        neutron_profile_ =
            spacetime::solve_tov_profile(spacetime::TovSettings{});
    }
}

void Renderer::advance_nbody(double delta_seconds)
{
    if (spacetime_settings_.mode != spacetime::SpacetimeDemoMode::nbody ||
        nbody_state_.bodies.empty()) {
        return;
    }
    nbody_accumulator_ += std::clamp(delta_seconds, 0.0, 1.0 / 15.0);
    for (std::uint32_t steps = 0;
         steps < 32U && nbody_accumulator_ >= nbody_settings_.time_step;
         ++steps) {
        spacetime::step_nbody(nbody_state_, nbody_settings_);
        nbody_accumulator_ -= nbody_settings_.time_step;
    }
}

void Renderer::update_post_process_descriptors()
{
    bloom_pass_.set_scene_input(hdr_color_image_.view(),
                                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    tone_map_pass_.set_input_images(hdr_color_image_.view(),
                                    VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                                    bloom_pass_.bloom_view(),
                                    bloom_pass_.descriptor_layout());
}

void Renderer::create_swapchain_sync()
{
    const auto device = device_.logical_device();
    image_render_finished_.resize(swapchain_.image_count(), VK_NULL_HANDLE);

    for (std::size_t index = 0; index < image_render_finished_.size();
         ++index) {
        image_render_finished_[index] = vk::create_binary_semaphore(device);
        vk::set_object_name(device,
                            VK_OBJECT_TYPE_SEMAPHORE,
                            vk::object_handle(image_render_finished_[index]),
                            "Swapchain Image Render Finished Semaphore " +
                                std::to_string(index));
    }
}

void Renderer::destroy_frame_contexts() noexcept
{
    const auto device = device_.logical_device();
    for (auto& frame : frames_) {
        if (frame.in_flight != VK_NULL_HANDLE) {
            vkDestroyFence(device, frame.in_flight, nullptr);
            frame.in_flight = VK_NULL_HANDLE;
        }
        if (frame.image_available != VK_NULL_HANDLE) {
            vkDestroySemaphore(device, frame.image_available, nullptr);
            frame.image_available = VK_NULL_HANDLE;
        }
        if (frame.command_pool != VK_NULL_HANDLE) {
            vkDestroyCommandPool(device, frame.command_pool, nullptr);
            frame.command_pool = VK_NULL_HANDLE;
            frame.command_buffer = VK_NULL_HANDLE;
        }
    }
}

void Renderer::destroy_swapchain_sync() noexcept
{
    const auto device = device_.logical_device();
    for (auto& semaphore : image_render_finished_) {
        if (semaphore != VK_NULL_HANDLE) {
            vkDestroySemaphore(device, semaphore, nullptr);
            semaphore = VK_NULL_HANDLE;
        }
    }
    image_render_finished_.clear();
}

void Renderer::recreate_swapchain()
{
    const auto extent = window_.framebuffer_extent();
    if (extent.width == 0 || extent.height == 0) {
        return;
    }

    wait_idle();
    completed_submission_ = last_submission_;
    deferred_deletions_.collect(completed_submission_);
    for (std::uint32_t index = 0; index < swapchain_.image_count(); ++index) {
        image_states_.forget(swapchain_.image(index));
    }
    image_states_.forget(depth_image_.handle());
    image_states_.forget(hdr_color_image_.handle());
    if (spacetime_pass_) {
        image_states_.forget(spacetime_scene_color_image_.handle());
    }
    if (path_trace_pass_) {
        image_states_.forget(path_trace_pass_->raw_image());
        image_states_.forget(path_trace_pass_->denoised_image());
    }
    image_states_.forget(bloom_pass_.extract_image());
    image_states_.forget(bloom_pass_.blur_image());
    if (compute_image_pass_) {
        image_states_.forget(compute_image_pass_->image());
    }
    imgui_layer_->clear_debug_images();
    destroy_swapchain_sync();
    swapchain_.recreate(extent);
    create_depth_resources();
    create_hdr_resources();
    if (spacetime_pass_) {
        create_spacetime_target();
    }
    if (path_trace_pass_) {
        path_trace_pass_->recreate(swapchain_.extent());
        path_trace_settings_.accumulated_samples = 0U;
    }
    bloom_pass_.recreate(swapchain_.extent(),
                         render::hdr_scene_color_format,
                         pipeline_cache_.handle());
    if (compute_image_pass_) {
        compute_image_pass_->recreate(swapchain_.extent());
    }
    create_swapchain_sync();
    triangle_pass_.recreate(swapchain_.format(), depth_format_);
    mesh_pass_.recreate(render::hdr_scene_color_format, depth_format_);
    tone_map_pass_.recreate(swapchain_.format(), pipeline_cache_.handle());
    update_post_process_descriptors();
    imgui_layer_->on_swapchain_recreated(
        swapchain_.format(),
        static_cast<std::uint32_t>(swapchain_.image_count()));
    imgui_layer_->set_shadow_debug_image(shadow_pass_.sampler(),
                                         shadow_pass_.depth_view(),
                                         shadow_pass_.descriptor_layout());
    if (compute_image_pass_) {
        imgui_layer_->set_compute_debug_image(
            compute_image_pass_->sampler(),
            compute_image_pass_->image_view(),
            compute_image_pass_->descriptor_layout());
    }
    if (path_trace_pass_) {
        imgui_layer_->set_path_trace_debug_images(
            path_trace_pass_->sampler(),
            path_trace_pass_->raw_view(),
            path_trace_pass_->denoised_view(),
            path_trace_pass_->descriptor_layout());
    }
}

void Renderer::update_stats(double delta_seconds)
{
    const auto frame_index = static_cast<std::uint32_t>(last_submission_);
    if (!profile_validation_ && !imgui_layer_->profiling()) {
        gpu_profile_ = {};
    }
    auto memory = stats_.gpu_memory;
    if (profile_validation_ || imgui_layer_->profiler_open()) {
        if (memory.heap_count == 0 || frame_index % 30U == 0) {
            memory = tools::read_gpu_memory_budget(allocator_, frame_index);
        }
    } else {
        memory = {};
    }
    vmaSetCurrentFrameIndex(allocator_.handle(), frame_index);
    stats_ = render::RendererStats{
        .frame_time_ms = delta_seconds * 1000.0,
        .gpu_frame_time_ms = gpu_profile_.gpu_frame_time_ms,
        .gpu_pass_timings = gpu_profile_.passes,
        .gpu_memory = memory,
        .gpu_timestamps_supported = gpu_profiler_.timestamps_supported(),
    };
}

void Renderer::frame_camera_to_scene(glm::vec4 bounds_sphere)
{
    const auto center = glm::vec3{bounds_sphere};
    const float radius = std::max(bounds_sphere.w, 1.0F);
    camera_.position = center + glm::vec3{0.0F, radius * 0.35F, radius * 2.4F};
    camera_.yaw_radians = 0.0F;
    camera_.pitch_radians = -0.12F;
    camera_.near_plane = std::max(0.01F, radius / 1000.0F);
    camera_.far_plane = std::max(1000.0F, radius * 8.0F);
    camera_controller_.move_speed = std::max(3.0F, radius * 0.75F);
    previous_camera_ = camera_;
}

void Renderer::follow_player(glm::vec3 position)
{
    camera_.position = position + glm::vec3{0.0F, 2.8F, 4.2F};
    camera_.yaw_radians = 0.0F;
    camera_.pitch_radians = -0.58F;
}

scene::Scene& Renderer::active_scene()
{
    auto* scene = asset_manager_.scene(scene_handle_);
    if (scene == nullptr) {
        throw std::runtime_error("Renderer active scene handle is invalid.");
    }
    return *scene;
}

const scene::Scene& Renderer::active_scene() const
{
    const auto* scene = asset_manager_.scene(scene_handle_);
    if (scene == nullptr) {
        throw std::runtime_error("Renderer active scene handle is invalid.");
    }
    return *scene;
}

spacetime::SpacetimeLensProjection
Renderer::spacetime_lens_projection(const CameraGpuData& camera_data) const
{
    const auto settings =
        spacetime::clamp_spacetime_settings(spacetime_settings_);
    const bool has_source_scene = scene_assets_.bundle.is_valid();
    auto world_position = spacetime_black_hole_preset_.black_hole_position;
    auto horizon_radius =
        std::max(settings.mode == spacetime::SpacetimeDemoMode::blackhole
                     ? spacetime_black_hole_preset_.black_hole_world_radius
                     : settings.radius *
                           spacetime_black_hole_preset_.black_hole_world_radius,
                 0.05F);
    if (has_source_scene) {
        const auto bounds = scene_assets_.stats.bounds_sphere;
        const auto radius = std::max(bounds.w, 1.0F);
        world_position = glm::vec3{bounds};
        horizon_radius =
            std::max(radius * settings.radius * 0.12F, radius * 0.02F);
    }
    auto lens =
        spacetime::project_spacetime_lens_object(settings,
                                                 world_position,
                                                 horizon_radius,
                                                 camera_data.view,
                                                 camera_data.projection,
                                                 camera_data.view_projection);
    lens.source_scene_enabled = has_source_scene;
    return lens;
}

void Renderer::update_camera(double delta_seconds, const InputTick& input)
{
    const auto cursor_delta = input.cursor_delta();
    const bool keyboard_blocked = imgui_layer_->wants_keyboard();
    const bool mouse_blocked = imgui_layer_->wants_mouse();
    const CameraControlState controls{
        .move_forward = !keyboard_blocked && input.is_key_down(Key::w),
        .move_backward = !keyboard_blocked && input.is_key_down(Key::s),
        .move_left = !keyboard_blocked && input.is_key_down(Key::a),
        .move_right = !keyboard_blocked && input.is_key_down(Key::d),
        .move_up = !keyboard_blocked && input.is_key_down(Key::e),
        .move_down = !keyboard_blocked && input.is_key_down(Key::q),
        .look_enabled =
            !mouse_blocked && (input.is_cursor_captured() ||
                               input.is_mouse_button_down(MouseButton::right)),
        .mouse_delta_x =
            mouse_blocked ? 0.0F : static_cast<float>(cursor_delta.x),
        .mouse_delta_y =
            mouse_blocked ? 0.0F : static_cast<float>(cursor_delta.y),
        .delta_seconds = static_cast<float>(delta_seconds),
    };
    update_fly_camera(camera_, controls, camera_controller_);
}

CameraGpuData
Renderer::update_camera_buffer(vk::FrameContext& frame,
                               double delta_seconds,
                               std::optional<double> interpolation)
{
    if (!interpolation && !physics_.player_position()) {
        update_camera(delta_seconds, window_.input().latch_tick());
        previous_camera_ = camera_;
    }

    auto display_camera = camera_;
    if (spacetime_settings_.mode == spacetime::SpacetimeDemoMode::blackhole) {
        display_camera.vertical_fov_radians =
            glm::radians(spacetime_settings_.fov_degrees);
    }
    if (interpolation && std::isfinite(*interpolation)) {
        const auto alpha =
            static_cast<float>(std::clamp(*interpolation, 0.0, 1.0));
        display_camera.position =
            glm::mix(previous_camera_.position, camera_.position, alpha);
        display_camera.yaw_radians =
            std::lerp(previous_camera_.yaw_radians, camera_.yaw_radians, alpha);
        display_camera.pitch_radians = std::lerp(
            previous_camera_.pitch_radians, camera_.pitch_radians, alpha);
    }

    const auto extent = swapchain_.extent();
    const float aspect_ratio =
        static_cast<float>(extent.width) / static_cast<float>(extent.height);
    const auto gpu_data = camera_gpu_data(display_camera, aspect_ratio);
    frame.camera_buffer.write(camera_bytes(gpu_data));
    return gpu_data;
}

void Renderer::update_lighting_buffer(vk::FrameContext& frame)
{
    auto lighting_data = active_scene().lighting_gpu_data();
    lighting_data.ibl_parameters = {
        environment_settings_.ibl_enabled ? 1.0F : 0.0F,
        environment_settings_.ibl_intensity,
    };
    lighting_data.material_debug_mode =
        static_cast<std::uint32_t>(imgui_layer_->material_debug_mode());
    frame.lighting_buffer.write(lighting_bytes(lighting_data));
}

render::ShadowGpuData
Renderer::update_shadow_buffer(vk::FrameContext& frame,
                               std::span<const render::DrawPacket> draws)
{
    const auto shadow_data =
        render::shadow_gpu_data(active_scene().directional_lights(),
                                shadow_settings_,
                                draws,
                                shadow_pass_.resolution());
    frame.shadow_buffer.write(std::as_bytes(std::span{&shadow_data, 1}));
    return shadow_data;
}

render::RenderGraphImageStates
Renderer::record_command_buffer(VkCommandBuffer command_buffer,
                                std::uint32_t image_index,
                                const vk::FrameContext& frame,
                                std::span<const render::DrawPacket> draws,
                                const render::ShadowGpuData& shadow_data,
                                const CameraGpuData& camera_data,
                                const compute::SimulationStep& simulation_step,
                                double elapsed_seconds)
{
    const VkCommandBufferBeginInfo begin_info{
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .pNext = nullptr,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
        .pInheritanceInfo = nullptr,
    };
    check_vk(vkBeginCommandBuffer(command_buffer, &begin_info),
             "Failed to begin command buffer.");
    gpu_profiler_.begin_frame(command_buffer,
                              current_frame_,
                              profile_validation_ || imgui_layer_->profiling());

    const bool spacetime_enabled =
        spacetime::is_spacetime_enabled(spacetime_settings_.mode);
    const auto& scene_color_image =
        spacetime_enabled ? spacetime_scene_color_image_ : hdr_color_image_;
    const auto image = swapchain_.image(image_index);
    const auto image_view = swapchain_.image_view(image_index);
    const auto extent = swapchain_.extent();
    render::RenderGraph graph{};
    const auto shadow_depth = graph.add_image("shadow_depth",
                                              shadow_pass_.depth_image(),
                                              VK_IMAGE_ASPECT_DEPTH_BIT,
                                              VK_IMAGE_LAYOUT_UNDEFINED);
    const auto hdr_color = graph.add_image("hdr_color",
                                           hdr_color_image_.handle(),
                                           VK_IMAGE_ASPECT_COLOR_BIT,
                                           VK_IMAGE_LAYOUT_UNDEFINED);
    std::uint32_t scene_color = hdr_color;
    if (spacetime_enabled) {
        scene_color = graph.add_image("spacetime_scene_color",
                                      spacetime_scene_color_image_.handle(),
                                      VK_IMAGE_ASPECT_COLOR_BIT,
                                      VK_IMAGE_LAYOUT_UNDEFINED);
    }
    const auto scene_depth = graph.add_image("scene_depth",
                                             depth_image_.handle(),
                                             VK_IMAGE_ASPECT_DEPTH_BIT,
                                             VK_IMAGE_LAYOUT_UNDEFINED);
    const auto bloom_extract = graph.add_image("bloom_extract",
                                               bloom_pass_.extract_image(),
                                               VK_IMAGE_ASPECT_COLOR_BIT,
                                               VK_IMAGE_LAYOUT_UNDEFINED);
    const auto bloom_blur = graph.add_image("bloom_blur",
                                            bloom_pass_.blur_image(),
                                            VK_IMAGE_ASPECT_COLOR_BIT,
                                            VK_IMAGE_LAYOUT_UNDEFINED);
    // The acquire semaphore provides the execution scope for the presented image.
    const auto swapchain_image = graph.add_image("swapchain",
                                                 image,
                                                 VK_IMAGE_ASPECT_COLOR_BIT,
                                                 VK_IMAGE_LAYOUT_UNDEFINED,
                                                 render::AccessKind::present);
    const auto shadow_pass = graph.add_pass("Directional Shadow Pass");
    graph.use_image(
        shadow_pass, shadow_depth, render::AccessKind::depth_attachment_write);
    std::optional<std::uint32_t> gpu_particles;
    if (particle_pass_ && particle_settings_.preview_enabled &&
        !spacetime_enabled) {
        gpu_particles =
            graph.add_buffer("gpu_particles",
                             particle_pass_->particle_buffer(),
                             particle_pass_->particle_buffer_size(),
                             render::AccessKind::storage_buffer_read_write,
                             VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT |
                                 VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT);
        if (simulation_step.should_dispatch) {
            const auto particle_update_pass =
                graph.add_pass("GPU Particle Update");
            graph.use_buffer(particle_update_pass,
                             *gpu_particles,
                             render::AccessKind::storage_buffer_read_write);
        }
    }
    std::optional<std::uint32_t> compute_output;
    if (compute_image_pass_ && imgui_layer_->playground_open() &&
        compute_image_settings_.enabled) {
        compute_output = graph.add_image("compute_output",
                                         compute_image_pass_->image(),
                                         VK_IMAGE_ASPECT_COLOR_BIT,
                                         VK_IMAGE_LAYOUT_UNDEFINED);
        const auto pass = graph.add_pass("Compute Image Pass");
        graph.use_image(
            pass, *compute_output, render::AccessKind::storage_image_write);
    }
    const auto hdr_scene_pass = graph.add_pass("HDR Scene Pass");
    graph.use_image(
        hdr_scene_pass, shadow_depth, render::AccessKind::sampled_read);
    graph.use_image(hdr_scene_pass,
                    scene_color,
                    render::AccessKind::color_attachment_read_write);
    graph.use_image(hdr_scene_pass,
                    scene_depth,
                    render::AccessKind::depth_attachment_write);
    if (gpu_particles) {
        graph.use_buffer(hdr_scene_pass,
                         *gpu_particles,
                         render::AccessKind::vertex_storage_buffer_read);
    }
    std::optional<std::uint32_t> path_trace_raw;
    std::optional<std::uint32_t> path_trace_denoised;
    if (path_trace_settings_.enabled && imgui_layer_->rendering_open()) {
        const auto pass = graph.add_pass("Path Trace Pass");
        path_trace_raw = graph.add_image("path_trace_raw",
                                         path_trace_pass_->raw_image(),
                                         VK_IMAGE_ASPECT_COLOR_BIT,
                                         VK_IMAGE_LAYOUT_UNDEFINED);
        graph.use_image(
            pass, *path_trace_raw, render::AccessKind::storage_image_write);
        if (path_trace_settings_.denoise_enabled) {
            path_trace_denoised =
                graph.add_image("path_trace_denoised",
                                path_trace_pass_->denoised_image(),
                                VK_IMAGE_ASPECT_COLOR_BIT,
                                VK_IMAGE_LAYOUT_UNDEFINED);
            graph.use_image(pass,
                            *path_trace_denoised,
                            render::AccessKind::storage_image_write);
        }
    }
    if (spacetime_enabled) {
        const auto pass = graph.add_pass("Spacetime Pass");
        graph.use_image(
            pass, scene_color, render::AccessKind::compute_sampled_read);
        graph.use_image(
            pass, hdr_color, render::AccessKind::storage_image_write);
    }
    const auto bloom_extract_pass = graph.add_pass("Bloom Extract Pass");
    graph.use_image(
        bloom_extract_pass, hdr_color, render::AccessKind::sampled_read);
    graph.use_image(bloom_extract_pass,
                    bloom_extract,
                    render::AccessKind::color_attachment_write);
    const auto bloom_blur_x_pass = graph.add_pass("Bloom Blur X Pass");
    graph.use_image(
        bloom_blur_x_pass, bloom_extract, render::AccessKind::sampled_read);
    graph.use_image(bloom_blur_x_pass,
                    bloom_blur,
                    render::AccessKind::color_attachment_write);
    const auto bloom_blur_y_pass = graph.add_pass("Bloom Blur Y Pass");
    graph.use_image(
        bloom_blur_y_pass, bloom_blur, render::AccessKind::sampled_read);
    graph.use_image(bloom_blur_y_pass,
                    bloom_extract,
                    render::AccessKind::color_attachment_write);
    const auto tone_map_pass = graph.add_pass("Tone Map Pass");
    graph.use_image(tone_map_pass, hdr_color, render::AccessKind::sampled_read);
    graph.use_image(
        tone_map_pass, bloom_extract, render::AccessKind::sampled_read);
    graph.use_image(tone_map_pass,
                    swapchain_image,
                    render::AccessKind::color_attachment_write);
    const auto imgui_pass = graph.add_pass("Dear ImGui Overlay");
    graph.use_image(imgui_pass,
                    swapchain_image,
                    render::AccessKind::color_attachment_read_write);
    if (compute_output) {
        graph.use_image(
            imgui_pass, *compute_output, render::AccessKind::sampled_read);
    }
    graph.use_image(imgui_pass, shadow_depth, render::AccessKind::sampled_read);
    if (path_trace_raw) {
        graph.use_image(
            imgui_pass, *path_trace_raw, render::AccessKind::sampled_read);
    }
    if (path_trace_denoised) {
        graph.use_image(
            imgui_pass, *path_trace_denoised, render::AccessKind::sampled_read);
    }
    const auto present_pass = graph.add_pass("Present");
    graph.use_image(present_pass, swapchain_image, render::AccessKind::present);
    auto compiled_graph = graph.compile(image_states_);

    {
        const vk::ScopedCommandLabel frame_label{
            command_buffer, "Frame", 0.1F, 0.4F, 0.9F};

        {
            const auto timing = gpu_profiler_.time_pass(
                command_buffer, current_frame_, "Directional Shadow Pass");
            compiled_graph.emit_barriers_for_pass(command_buffer,
                                                  "Directional Shadow Pass");
            const vk::ScopedCommandLabel shadow_label{
                command_buffer, "Directional Shadow Pass", 0.6F, 0.5F, 0.1F};
            shadow_pass_.record(
                command_buffer,
                draws,
                shadow_data,
                [this](render::MaterialHandle handle) {
                    if (!handle) {
                        handle = material_viewer_assets_.material;
                    }
                    const auto* material = asset_manager_.material_desc(handle);
                    const auto alpha_mode =
                        material == nullptr ? render::MaterialAlphaMode::opaque
                                            : material->alpha_mode;
                    return passes::ShadowMaterial{
                        .alpha_mode = alpha_mode,
                        .descriptor_set =
                            alpha_mode == render::MaterialAlphaMode::mask
                                ? mesh_pass_.descriptor_set_for(handle)
                                : VK_NULL_HANDLE,
                    };
                });
        }

        if (gpu_particles && simulation_step.should_dispatch) {
            const auto timing = gpu_profiler_.time_pass(
                command_buffer, current_frame_, "GPU Particle Update");
            compiled_graph.emit_barriers_for_pass(command_buffer,
                                                  "GPU Particle Update");
            const vk::ScopedCommandLabel particle_update_label{
                command_buffer, "GPU Particle Update", 1.0F, 0.45F, 0.1F};
            particle_pass_->record_update(
                command_buffer, particle_settings_, simulation_step);
        }

        if (compute_output) {
            const auto timing = gpu_profiler_.time_pass(
                command_buffer, current_frame_, "Compute Image Pass");
            compiled_graph.emit_barriers_for_pass(command_buffer,
                                                  "Compute Image Pass");
            const vk::ScopedCommandLabel compute_label{
                command_buffer, "Compute Image Pass", 0.1F, 0.7F, 0.95F};
            compute_image_pass_->record(
                command_buffer, elapsed_seconds, compute_image_settings_);
        }

        {
            const auto timing = gpu_profiler_.time_pass(
                command_buffer, current_frame_, "HDR Scene Pass");
            compiled_graph.emit_barriers_for_pass(command_buffer,
                                                  "HDR Scene Pass");
            const vk::ScopedCommandLabel scene_label{
                command_buffer, "HDR Scene Pass", 0.2F, 0.8F, 0.3F};
            const auto clear_color =
                passes::animated_clear_color(elapsed_seconds);
            clear_pass_.begin(command_buffer,
                              scene_color_image.view(),
                              depth_image_.view(),
                              extent,
                              clear_color);
            skybox_pass_.record(command_buffer,
                                extent,
                                frame,
                                environment_settings_.skybox_enabled);
            mesh_pass_.record(command_buffer, extent, frame, draws);
            if (gpu_particles) {
                particle_pass_->record_render(
                    command_buffer, extent, particle_settings_);
            }
            clear_pass_.end(command_buffer);
        }

        if (path_trace_raw) {
            const auto timing = gpu_profiler_.time_pass(
                command_buffer, current_frame_, "Path Trace Pass");
            compiled_graph.emit_barriers_for_pass(command_buffer,
                                                  "Path Trace Pass");
            const vk::ScopedCommandLabel path_trace_label{
                command_buffer, "Path Trace Pass", 0.8F, 0.25F, 0.95F};
            path_trace_pass_->record(command_buffer, path_trace_settings_);
        }

        if (spacetime_enabled) {
            const auto timing = gpu_profiler_.time_pass(
                command_buffer, current_frame_, "Spacetime Pass");
            compiled_graph.emit_barriers_for_pass(command_buffer,
                                                  "Spacetime Pass");
            const vk::ScopedCommandLabel spacetime_label{
                command_buffer, "Spacetime Pass", 0.05F, 0.85F, 0.95F};
            spacetime_pass_->record(
                command_buffer,
                extent,
                current_frame_,
                static_cast<std::uint32_t>(last_submission_),
                elapsed_seconds,
                glm::inverse(camera_data.view_projection),
                glm::vec3{camera_data.camera_position},
                spacetime_settings_,
                spacetime_black_hole_preset_,
                spacetime_lens_projection(camera_data),
                nbody_state_,
                neutron_profile_);
        }

        {
            const auto timing = gpu_profiler_.time_pass(
                command_buffer, current_frame_, "Bloom Extract Pass");
            compiled_graph.emit_barriers_for_pass(command_buffer,
                                                  "Bloom Extract Pass");
            const vk::ScopedCommandLabel bloom_label{
                command_buffer, "Bloom Extract Pass", 0.95F, 0.45F, 0.1F};
            bloom_pass_.record_extract(command_buffer, bloom_settings_);
        }

        {
            const auto timing = gpu_profiler_.time_pass(
                command_buffer, current_frame_, "Bloom Blur X Pass");
            compiled_graph.emit_barriers_for_pass(command_buffer,
                                                  "Bloom Blur X Pass");
            const vk::ScopedCommandLabel bloom_label{
                command_buffer, "Bloom Blur X Pass", 0.95F, 0.6F, 0.1F};
            bloom_pass_.record_horizontal_blur(command_buffer, bloom_settings_);
        }

        {
            const auto timing = gpu_profiler_.time_pass(
                command_buffer, current_frame_, "Bloom Blur Y Pass");
            compiled_graph.emit_barriers_for_pass(command_buffer,
                                                  "Bloom Blur Y Pass");
            const vk::ScopedCommandLabel bloom_label{
                command_buffer, "Bloom Blur Y Pass", 0.95F, 0.7F, 0.1F};
            bloom_pass_.record_vertical_blur(command_buffer, bloom_settings_);
        }

        {
            const auto timing = gpu_profiler_.time_pass(
                command_buffer, current_frame_, "Tone Map Pass");
            compiled_graph.emit_barriers_for_pass(command_buffer,
                                                  "Tone Map Pass");
            const vk::ScopedCommandLabel tone_map_label{
                command_buffer, "Tone Map Pass", 0.7F, 0.2F, 0.9F};
            const auto bloom_settings =
                render::clamp_bloom_settings(bloom_settings_);
            const float bloom_intensity =
                bloom_settings.enabled ? bloom_settings.intensity : 0.0F;
            tone_map_pass_.record(command_buffer,
                                  image_view,
                                  extent,
                                  tone_map_settings_,
                                  bloom_intensity);
        }

        {
            const auto timing = gpu_profiler_.time_pass(
                command_buffer, current_frame_, "Dear ImGui Overlay");
            compiled_graph.emit_barriers_for_pass(command_buffer,
                                                  "Dear ImGui Overlay");
            imgui_layer_->render(command_buffer, image_view, extent);
        }

        compiled_graph.emit_barriers_for_pass(command_buffer, "Present");
    }

    gpu_profiler_.end_frame(command_buffer, current_frame_);
    check_vk(vkEndCommandBuffer(command_buffer),
             "Failed to end command buffer.");
    return std::move(compiled_graph.final_image_states);
}

} // namespace lg
