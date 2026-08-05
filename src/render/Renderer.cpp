#include "render/Renderer.hpp"

#include "app/MaterialViewer.hpp"
#include "core/Logger.hpp"
#include "render/RenderGraph.hpp"
#include "tools/GpuProfiler.hpp"
#include "vk/Commands.hpp"
#include "vk/DebugUtils.hpp"
#include "vk/Image.hpp"
#include "vk/Sync.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_inverse.hpp>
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
    constexpr std::array candidates{
        VK_FORMAT_D32_SFLOAT,
        VK_FORMAT_D32_SFLOAT_S8_UINT,
        VK_FORMAT_D24_UNORM_S8_UINT,
    };

    for (const auto format : candidates) {
        VkFormatProperties properties{};
        vkGetPhysicalDeviceFormatProperties(
            physical_device, format, &properties);
        if ((properties.optimalTilingFeatures &
             VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) != 0U) {
            return format;
        }
    }

    throw std::runtime_error("Failed to find a supported depth format.");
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

[[nodiscard]] render::MaterialGpuData make_spacetime_material(
    glm::vec4 base_color, float metallic, float roughness, glm::vec3 emissive)
{
    return render::MaterialGpuData{
        .base_color = base_color,
        .pbr_factors = {metallic,
                        roughness,
                        1.0F,
                        static_cast<float>(render::MaterialDebugMode::lit)},
        .emissive = glm::vec4{emissive, 0.0F},
        .ibl_parameters = {1.0F, 0.45F, 1.0F, 0.0F},
    };
}

[[nodiscard]] SpacetimeShowcaseMaterials
create_spacetime_showcase_materials(assets::AssetManager& asset_manager)
{
    return SpacetimeShowcaseMaterials{
        .gold = asset_manager.add_material(
            "Spacetime Gold",
            make_spacetime_material({1.0F, 0.72F, 0.22F, 1.0F},
                                    0.85F,
                                    0.28F,
                                    {0.9F, 0.32F, 0.06F})),
        .cyan = asset_manager.add_material(
            "Spacetime Cyan",
            make_spacetime_material({0.18F, 0.76F, 1.0F, 1.0F},
                                    0.25F,
                                    0.34F,
                                    {0.04F, 0.42F, 0.9F})),
        .magenta = asset_manager.add_material(
            "Spacetime Magenta",
            make_spacetime_material({1.0F, 0.18F, 0.62F, 1.0F},
                                    0.1F,
                                    0.42F,
                                    {0.65F, 0.04F, 0.42F})),
        .white = asset_manager.add_material(
            "Spacetime White",
            make_spacetime_material(
                {0.92F, 0.96F, 1.0F, 1.0F}, 0.0F, 0.2F, {0.85F, 0.9F, 1.0F})),
        .black = asset_manager.add_material(
            "Spacetime Black",
            make_spacetime_material(
                {0.0F, 0.0F, 0.0F, 1.0F}, 0.0F, 0.9F, {0.0F, 0.0F, 0.0F})),
    };
}

[[nodiscard]] bool
uses_spacetime_scene_source(spacetime::SpacetimeDemoMode mode) noexcept
{
    return mode == spacetime::SpacetimeDemoMode::lensing ||
           mode == spacetime::SpacetimeDemoMode::blackhole;
}

[[nodiscard]] std::vector<VkImageView>
swapchain_image_views(const vk::Swapchain& swapchain)
{
    std::vector<VkImageView> image_views;
    image_views.reserve(swapchain.image_count());
    for (std::size_t index = 0; index < swapchain.image_count(); ++index) {
        image_views.push_back(
            swapchain.image_view(static_cast<std::uint32_t>(index)));
    }
    return image_views;
}

} // namespace

Renderer::Renderer(Window& window, RendererConfig config)
    : window_{window}, context_{window, config.enable_validation},
      device_{context_}, allocator_{context_, device_},
      swapchain_{device_, context_, window.framebuffer_extent()},
      asset_manager_{device_, allocator_},
      depth_format_{select_depth_format(device_.physical_device())},
      triangle_pass_{
          device_, pipeline_cache_, swapchain_.format(), depth_format_},
      shadow_pass_{
          device_, allocator_, depth_format_, config.shadow_resolution},
      skybox_pass_{device_, allocator_, render::hdr_scene_color_format},
      tone_map_pass_{device_, swapchain_.format()},
      bloom_pass_{device_,
                  allocator_,
                  swapchain_.extent(),
                  render::hdr_scene_color_format},
      compute_image_pass_{device_, allocator_, swapchain_.extent()},
      path_trace_pass_{device_, allocator_, swapchain_.extent()},
      spacetime_pass_{device_, allocator_, frames_in_flight},
      particle_pass_{device_, allocator_, pipeline_cache_, swapchain_.format()},
      particle_overlay_enabled_{config.enable_particle_overlay &&
                                !config.gltf_scene_path.has_value()}
{
    try {
        spacetime_settings_ =
            spacetime::make_spacetime_demo_settings(config.spacetime_mode);
        spacetime_black_hole_preset_ =
            spacetime::load_spacetime_black_hole_preset(
                spacetime::spacetime_black_hole_preset_path());
        if (config.spacetime_mode == spacetime::SpacetimeDemoMode::blackhole) {
            spacetime_settings_ = spacetime_black_hole_preset_.settings;
            camera_.position = spacetime_black_hole_preset_.camera_position;
            tone_map_settings_.exposure = spacetime_black_hole_preset_.exposure;
            bloom_settings_.intensity =
                spacetime_black_hole_preset_.bloom_intensity;
        }
        compute_queue_policy_ = compute::choose_compute_queue_policy(
            compute::query_queue_family_support(device_.physical_device(),
                                                context_.surface()));
        compute_queue_stats_ =
            compute::make_compute_queue_stats(compute_queue_policy_);
        material_viewer_assets_ = asset_manager_.load_material_viewer_assets();
        if (config.gltf_scene_path) {
            gltf_scene_assets_ =
                asset_manager_.load_gltf_scene_assets(*config.gltf_scene_path);
            frame_camera_to_scene(gltf_scene_assets_.stats.bounds_sphere);
            for (const auto& warning : gltf_scene_assets_.warnings) {
                log().warn("glTF scene: {}", warning);
            }
            log().info("Loaded glTF scene '{}' with {} primitive(s), {} "
                       "material(s), and {} texture reference(s).",
                       config.gltf_scene_path->string(),
                       gltf_scene_assets_.stats.primitive_count,
                       gltf_scene_assets_.stats.material_count,
                       gltf_scene_assets_.stats.texture_count);
        }
        const auto spacetime_materials =
            create_spacetime_showcase_materials(asset_manager_);
        spacetime_scene_handle_ = asset_manager_.add_scene(
            "Spacetime Showcase Source Scene",
            create_spacetime_showcase_scene(
                material_viewer_assets_.meshes,
                spacetime_materials,
                spacetime_black_hole_preset_.black_hole_position));
        mesh_pass_.initialize(device_,
                              allocator_,
                              pipeline_cache_,
                              asset_manager_,
                              material_viewer_assets_,
                              render::hdr_scene_color_format,
                              depth_format_);
        (void)asset_manager_.register_pipeline("Triangle Pipeline");
        (void)asset_manager_.register_pipeline("Directional Shadow Pipeline");
        (void)asset_manager_.register_pipeline("Skybox Pipeline");
        (void)asset_manager_.register_pipeline("Mesh Opaque Pipeline");
        (void)asset_manager_.register_pipeline("Bloom Extract Pipeline");
        (void)asset_manager_.register_pipeline("Bloom Blur Pipeline");
        (void)asset_manager_.register_pipeline("Tone Map Pipeline");
        if (!scene_handle_.is_valid()) {
            scene_handle_ = asset_manager_.add_scene(
                "Material Viewer Scene",
                create_material_viewer_scene(material_viewer_assets_.meshes),
                material_viewer_preset_path());
        }
        const auto presets = material_viewer_presets();
        if (!presets.empty()) {
            mesh_pass_.material_data() = presets.front().material;
            tone_map_settings_.exposure = presets.front().exposure;
        }
        create_depth_resources();
        create_hdr_resources();
        spacetime_pass_.set_output(hdr_color_image_.view());
        spacetime_pass_.set_scene_source(spacetime_scene_color_image_.view());
        update_post_process_descriptors();
        create_frame_contexts();
        skybox_pass_.create_descriptors(frames_);
        mesh_pass_.create_descriptors(frames_,
                                      shadow_pass_.sampler(),
                                      shadow_pass_.depth_view(),
                                      shadow_pass_.descriptor_layout(),
                                      skybox_pass_.environment_sampler(),
                                      skybox_pass_.environment_view(),
                                      skybox_pass_.environment_layout());
        create_swapchain_sync();
        const auto image_views = swapchain_image_views(swapchain_);
        imgui_layer_ =
            std::make_unique<render::ImGuiLayer>(render::ImGuiLayerCreateInfo{
                .window = window_.native_handle(),
                .instance = context_.instance(),
                .physical_device = device_.physical_device(),
                .device = device_.logical_device(),
                .queue_family = device_.queue_families().graphics,
                .queue = device_.graphics_queue(),
                .color_format = swapchain_.format(),
                .extent = swapchain_.extent(),
                .image_views = image_views,
                .min_image_count = frames_in_flight,
                .image_count =
                    static_cast<std::uint32_t>(swapchain_.image_count()),
            });
        imgui_layer_->set_shadow_debug_image(shadow_pass_.sampler(),
                                             shadow_pass_.depth_view(),
                                             shadow_pass_.descriptor_layout());
        imgui_layer_->set_bloom_debug_image(bloom_pass_.sampler(),
                                            bloom_pass_.bloom_view(),
                                            bloom_pass_.descriptor_layout());
        imgui_layer_->set_compute_debug_image(
            compute_image_pass_.sampler(),
            compute_image_pass_.image_view(),
            compute_image_pass_.descriptor_layout());
        imgui_layer_->set_path_trace_debug_images(
            path_trace_pass_.sampler(),
            path_trace_pass_.raw_view(),
            path_trace_pass_.denoised_view(),
            path_trace_pass_.descriptor_layout());
        update_post_process_descriptors();
        log().info("Renderer initialized");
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
    destroy_frame_contexts();
    destroy_swapchain_sync();
}

bool Renderer::draw_frame(double delta_seconds, double elapsed_seconds)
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
    frame.deferred_deletions.flush();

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

    update_stats(delta_seconds);
    if (spacetime_settings_.mode == spacetime::SpacetimeDemoMode::nbody) {
        nbody_accumulator_ += std::clamp(delta_seconds, 0.0, 1.0 / 15.0);
        std::uint32_t substeps = 0U;
        while (nbody_accumulator_ >= nbody_settings_.time_step &&
               substeps < 32U) {
            spacetime::step_nbody(nbody_state_, nbody_settings_);
            nbody_accumulator_ -= nbody_settings_.time_step;
            ++substeps;
        }
        if (substeps == 32U) {
            nbody_accumulator_ = 0.0;
        }
    }
    auto& scene = active_scene();
    const auto asset_snapshot = asset_manager_.debug_snapshot();
    imgui_layer_->begin_frame();
    async_compute_decision_ = compute::choose_async_compute_decision(
        compute_queue_policy_, async_compute_settings_);
    buffer_update_stats_ = compute::make_buffer_update_stats(
        buffer_update_settings_, static_cast<float>(elapsed_seconds));
    const auto particle_stats = particle_pass_.stats();
    spatial_hash_settings_.max_items = particle_settings_.particle_count;
    spatial_hash_stats_ = compute::make_spatial_hash_debug_stats(
        spatial_hash_settings_, particle_settings_.particle_count);
    boid_render_stats_ =
        compute::make_boid_render_stats(boid_settings_, boid_render_settings_);
    cloth_render_stats_ = compute::make_cloth_render_stats(
        cloth_settings_, cloth_render_settings_);
    terrain_render_stats_ =
        compute::make_terrain_render_stats(terrain_render_settings_);
    field_display_stats_ = compute::make_field_display_stats(field_settings_);
    field_brush_stats_ =
        compute::make_field_brush_stats(field_settings_, field_brush_settings_);
    simulation_counters_ = compute::make_simulation_debug_counters(
        particle_stats.particle_count, 0U, 0U, particle_stats.update_groups);
    path_trace_settings_.extent = rt::RaygenDebugExtent{
        .width = swapchain_.extent().width,
        .height = swapchain_.extent().height,
    };
    ++path_trace_settings_.frame_index;
    if (path_trace_settings_.enabled) {
        path_trace_settings_.accumulated_samples +=
            path_trace_settings_.samples_per_frame;
    } else {
        path_trace_settings_.accumulated_samples = 0U;
    }
    imgui_layer_->build_debug_panel(stats_,
                                    scene.directional_lights(),
                                    scene.point_lights(),
                                    mesh_pass_.material_data(),
                                    tone_map_settings_,
                                    bloom_settings_,
                                    compute_image_settings_,
                                    compute_image_pass_.stats(),
                                    path_trace_settings_,
                                    path_trace_pass_.stats(),
                                    spacetime_settings_,
                                    compute_queue_stats_,
                                    async_compute_settings_,
                                    async_compute_decision_,
                                    buffer_update_settings_,
                                    buffer_update_stats_,
                                    simulation_controls_,
                                    simulation_counters_,
                                    particle_settings_,
                                    particle_stats,
                                    spatial_hash_settings_,
                                    spatial_hash_stats_,
                                    boid_settings_,
                                    boid_render_settings_,
                                    boid_render_stats_,
                                    cloth_settings_,
                                    cloth_solve_settings_,
                                    cloth_render_settings_,
                                    cloth_render_stats_,
                                    terrain_settings_,
                                    terrain_render_settings_,
                                    terrain_render_stats_,
                                    field_settings_,
                                    field_simulation_settings_,
                                    field_brush_settings_,
                                    field_display_stats_,
                                    field_brush_stats_,
                                    environment_settings_,
                                    shadow_settings_,
                                    advanced_raster_settings_,
                                    asset_snapshot);
    auto simulation_step = compute::make_simulation_step(simulation_controls_);
    const bool full_view_spacetime =
        spacetime::is_spacetime_enabled(spacetime_settings_.mode);
    if (should_render_particle_overlay()) {
        particle_settings_.seed = simulation_step.seed;
        particle_pass_.prepare(particle_settings_, simulation_step);
    }
    const auto camera_data = update_camera_buffer(frame, delta_seconds);
    update_lighting_buffer(frame);
    const auto shadow_data = update_shadow_buffer(frame);
    auto& material_data = mesh_pass_.material_data();
    material_data.ibl_parameters = {
        environment_settings_.ibl_enabled ? 1.0F : 0.0F,
        environment_settings_.ibl_intensity,
        static_cast<float>(skybox_pass_.environment_mip_levels()),
        0.0F,
    };
    mesh_pass_.upload_material_data();
    if (!full_view_spacetime) {
        imgui_layer_->build_light_gizmos(camera_data,
                                         swapchain_.extent(),
                                         scene.directional_lights(),
                                         scene.point_lights());
    }
    record_command_buffer(frame.command_buffer,
                          image_index,
                          frame,
                          shadow_data,
                          camera_data,
                          simulation_step,
                          elapsed_seconds);

    const VkSemaphoreSubmitInfo wait_semaphore{
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .pNext = nullptr,
        .semaphore = frame.image_available,
        .value = 0,
        .stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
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
        .stageMask = VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT,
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
    spacetime_scene_color_image_ = vk::Image{
        allocator_,
        vk::ImageCreateInfo{
            .extent = desc.extent,
            .format = desc.format,
            .usage = desc.usage,
            .aspect = VK_IMAGE_ASPECT_COLOR_BIT,
            .memory_usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
            .debug_name = "Spacetime Scene Source Color",
        },
    };
}

void Renderer::update_post_process_descriptors()
{
    bloom_pass_.set_scene_input(hdr_color_image_.view(),
                                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    tone_map_pass_.set_input_images(hdr_color_image_.view(),
                                    VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                                    bloom_pass_.bloom_view(),
                                    bloom_pass_.descriptor_layout());
    spacetime_pass_.set_scene_source(spacetime_scene_color_image_.view(),
                                     VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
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
        frame.deferred_deletions.flush();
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
    imgui_layer_->release_swapchain_resources();
    destroy_swapchain_sync();
    swapchain_.recreate(extent);
    create_depth_resources();
    create_hdr_resources();
    spacetime_pass_.set_output(hdr_color_image_.view());
    spacetime_pass_.set_scene_source(spacetime_scene_color_image_.view());
    bloom_pass_.recreate(swapchain_.extent(), render::hdr_scene_color_format);
    compute_image_pass_.recreate(swapchain_.extent());
    path_trace_pass_.recreate(swapchain_.extent());
    particle_pass_.recreate(swapchain_.format());
    create_swapchain_sync();
    triangle_pass_.recreate(swapchain_.format(), depth_format_);
    mesh_pass_.recreate(render::hdr_scene_color_format, depth_format_);
    skybox_pass_.recreate(render::hdr_scene_color_format);
    tone_map_pass_.recreate(swapchain_.format());
    update_post_process_descriptors();
    const auto image_views = swapchain_image_views(swapchain_);
    imgui_layer_->on_swapchain_recreated(
        static_cast<std::uint32_t>(frames_in_flight),
        swapchain_.format(),
        swapchain_.extent(),
        image_views);
    update_post_process_descriptors();
    imgui_layer_->set_bloom_debug_image(bloom_pass_.sampler(),
                                        bloom_pass_.bloom_view(),
                                        bloom_pass_.descriptor_layout());
    imgui_layer_->set_compute_debug_image(
        compute_image_pass_.sampler(),
        compute_image_pass_.image_view(),
        compute_image_pass_.descriptor_layout());
    imgui_layer_->set_path_trace_debug_images(
        path_trace_pass_.sampler(),
        path_trace_pass_.raw_view(),
        path_trace_pass_.denoised_view(),
        path_trace_pass_.descriptor_layout());
}

void Renderer::update_stats(double delta_seconds)
{
    const auto extent = swapchain_.extent();
    const auto& scene = active_scene();
    stats_ = render::RendererStats{
        .frame_time_ms = delta_seconds * 1000.0,
        .fps = delta_seconds > 0.0 ? 1.0 / delta_seconds : 0.0,
        .swapchain_format = swapchain_.format(),
        .hdr_color_format = render::hdr_scene_color_format,
        .swapchain_extent = extent,
        .swapchain_image_count = swapchain_.image_count(),
        .draw_count = static_cast<std::uint32_t>(scene.renderable_count()),
        .submitted_draw_count =
            static_cast<std::uint32_t>(scene.renderable_count()),
        .instance_count = static_cast<std::uint32_t>(scene.renderable_count()),
        .visible_instance_count =
            static_cast<std::uint32_t>(scene.renderable_count()),
        .scene_primitive_count = gltf_scene_assets_.stats.primitive_count,
        .scene_material_count = gltf_scene_assets_.stats.material_count,
        .scene_texture_count = gltf_scene_assets_.stats.texture_count,
        .gpu_frame_time_ms = 0.0,
        .gpu_timed_pass_count = 0,
        .directional_light_count =
            static_cast<std::uint32_t>(scene.directional_light_count()),
        .point_light_count =
            static_cast<std::uint32_t>(scene.point_light_count()),
        .texture_mip_levels = mesh_pass_.texture_mip_levels(),
        .shadow_resolution = shadow_pass_.resolution(),
        .shadows_enabled = shadow_settings_.enabled,
        .bloom_extent = bloom_pass_.extent(),
        .bloom_enabled = bloom_settings_.enabled,
        .asset_count = asset_manager_.live_asset_count(),
        .pipeline_count = pipeline_cache_.size(),
        .estimated_gpu_bytes = tools::estimate_tiny_renderer_gpu_bytes(
            extent,
            swapchain_.image_count(),
            mesh_pass_.cube_mesh().index_count() +
                mesh_pass_.sphere_mesh().index_count() +
                mesh_pass_.obj_mesh().index_count() +
                mesh_pass_.gltf_mesh().index_count(),
            mesh_pass_.texture_mip_levels()),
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
}

scene::Scene& Renderer::active_scene()
{
    const auto handle =
        gltf_scene_assets_.scene.is_valid()
            ? gltf_scene_assets_.scene
            : (uses_spacetime_scene_source(spacetime_settings_.mode)
                   ? spacetime_scene_handle_
                   : scene_handle_);
    auto* scene = asset_manager_.scene(handle);
    if (scene == nullptr) {
        throw std::runtime_error("Renderer active scene handle is invalid.");
    }
    return *scene;
}

const scene::Scene& Renderer::active_scene() const
{
    const auto handle =
        gltf_scene_assets_.scene.is_valid()
            ? gltf_scene_assets_.scene
            : (uses_spacetime_scene_source(spacetime_settings_.mode)
                   ? spacetime_scene_handle_
                   : scene_handle_);
    const auto* scene = asset_manager_.scene(handle);
    if (scene == nullptr) {
        throw std::runtime_error("Renderer active scene handle is invalid.");
    }
    return *scene;
}

bool Renderer::should_render_particle_overlay() const noexcept
{
    return particle_overlay_enabled_ &&
           !spacetime::is_spacetime_enabled(spacetime_settings_.mode);
}

spacetime::SpacetimeLensProjection
Renderer::spacetime_lens_projection(const CameraGpuData& camera_data) const
{
    const auto settings =
        spacetime::clamp_spacetime_settings(spacetime_settings_);

    glm::vec3 world_position = spacetime_black_hole_preset_.black_hole_position;
    float world_horizon_radius =
        std::max(settings.mode == spacetime::SpacetimeDemoMode::blackhole
                     ? spacetime_black_hole_preset_.black_hole_world_radius
                     : settings.radius *
                           spacetime_black_hole_preset_.black_hole_world_radius,
                 0.05F);

    if (gltf_scene_assets_.scene.is_valid()) {
        const auto bounds = gltf_scene_assets_.stats.bounds_sphere;
        const float scene_radius = std::max(bounds.w, 1.0F);
        world_position = glm::vec3{bounds};
        world_horizon_radius = std::max(scene_radius * settings.radius * 0.12F,
                                        scene_radius * 0.02F);
    }

    auto lens =
        spacetime::project_spacetime_lens_object(settings,
                                                 world_position,
                                                 world_horizon_radius,
                                                 camera_data.view,
                                                 camera_data.projection,
                                                 camera_data.view_projection);
    lens.source_scene_enabled = gltf_scene_assets_.scene.is_valid();
    return lens;
}
CameraGpuData Renderer::update_camera_buffer(vk::FrameContext& frame,
                                             double delta_seconds)
{
    if (spacetime_settings_.mode == spacetime::SpacetimeDemoMode::blackhole) {
        camera_.vertical_fov_radians =
            glm::radians(spacetime_settings_.fov_degrees);
    }
    auto& input = window_.input();
    const auto cursor_delta = input.consume_cursor_delta();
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

    const auto extent = swapchain_.extent();
    const float aspect_ratio =
        static_cast<float>(extent.width) / static_cast<float>(extent.height);
    const auto gpu_data = camera_gpu_data(camera_, aspect_ratio);
    frame.camera_buffer.write(camera_bytes(gpu_data));
    return gpu_data;
}

void Renderer::update_lighting_buffer(vk::FrameContext& frame)
{
    const auto lighting_data = active_scene().lighting_gpu_data();
    frame.lighting_buffer.write(lighting_bytes(lighting_data));
}

render::ShadowGpuData Renderer::update_shadow_buffer(vk::FrameContext& frame)
{
    const auto shadow_data = render::shadow_gpu_data(
        active_scene().directional_lights(), shadow_settings_);
    frame.shadow_buffer.write(std::as_bytes(std::span{&shadow_data, 1}));
    return shadow_data;
}

void Renderer::record_command_buffer(
    VkCommandBuffer command_buffer,
    std::uint32_t image_index,
    const vk::FrameContext& frame,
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

    const auto image = swapchain_.image(image_index);
    const auto image_view = swapchain_.image_view(image_index);
    const auto extent = swapchain_.extent();
    const bool spacetime_enabled =
        spacetime::is_spacetime_enabled(spacetime_settings_.mode);
    const bool render_particle_overlay = should_render_particle_overlay();
    const vk::Image& scene_color_image =
        spacetime_enabled ? spacetime_scene_color_image_ : hdr_color_image_;
    const auto draws = active_scene().build_draw_packets(
        [this](render::MeshHandle handle) {
            return asset_manager_.mesh(handle);
        },
        elapsed_seconds);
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
    const auto compute_output = graph.add_image("compute_output",
                                                compute_image_pass_.image(),
                                                VK_IMAGE_ASPECT_COLOR_BIT,
                                                VK_IMAGE_LAYOUT_UNDEFINED);
    const auto path_trace_raw = graph.add_image("path_trace_raw",
                                                path_trace_pass_.raw_image(),
                                                VK_IMAGE_ASPECT_COLOR_BIT,
                                                VK_IMAGE_LAYOUT_UNDEFINED);
    const auto path_trace_denoised =
        graph.add_image("path_trace_denoised",
                        path_trace_pass_.denoised_image(),
                        VK_IMAGE_ASPECT_COLOR_BIT,
                        VK_IMAGE_LAYOUT_UNDEFINED);
    const auto swapchain_image = graph.add_image("swapchain",
                                                 image,
                                                 VK_IMAGE_ASPECT_COLOR_BIT,
                                                 VK_IMAGE_LAYOUT_UNDEFINED);
    const auto shadow_pass = graph.add_pass("Directional Shadow Pass");
    graph.use_image(
        shadow_pass, shadow_depth, render::AccessKind::depth_attachment_write);
    const auto clear_pass = graph.add_pass("HDR/Depth Clear Pass");
    graph.use_image(
        clear_pass, scene_color, render::AccessKind::color_attachment_write);
    graph.use_image(
        clear_pass, scene_depth, render::AccessKind::depth_attachment_write);
    const auto skybox_pass = graph.add_pass("Skybox Pass");
    graph.use_image(
        skybox_pass, scene_color, render::AccessKind::color_attachment_write);
    const auto mesh_pass = graph.add_pass("Mesh Pass");
    graph.use_image(mesh_pass, shadow_depth, render::AccessKind::sampled_read);
    graph.use_image(
        mesh_pass, scene_color, render::AccessKind::color_attachment_write);
    graph.use_image(
        mesh_pass, scene_depth, render::AccessKind::depth_attachment_write);
    const auto path_trace_pass = graph.add_pass("Path Trace Pass");
    graph.use_image(path_trace_pass,
                    path_trace_raw,
                    render::AccessKind::storage_image_write);
    graph.use_image(path_trace_pass,
                    path_trace_denoised,
                    render::AccessKind::storage_image_write);
    if (spacetime_enabled) {
        const auto spacetime_pass = graph.add_pass("Spacetime Pass");
        graph.use_image(spacetime_pass,
                        scene_color,
                        render::AccessKind::compute_sampled_read);
        graph.use_image(
            spacetime_pass, hdr_color, render::AccessKind::storage_image_write);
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
    if (render_particle_overlay) {
        const auto gpu_particles =
            graph.add_buffer("gpu_particles",
                             particle_pass_.particle_buffer(),
                             particle_pass_.particle_buffer_size());
        const auto particle_update_pass = graph.add_pass("GPU Particle Update");
        graph.use_buffer(particle_update_pass,
                         gpu_particles,
                         render::AccessKind::storage_buffer_write);
        const auto particle_render_pass = graph.add_pass("GPU Particle Render");
        graph.use_buffer(particle_render_pass,
                         gpu_particles,
                         render::AccessKind::vertex_storage_buffer_read);
        graph.use_image(particle_render_pass,
                        swapchain_image,
                        render::AccessKind::color_attachment_write);
    }
    const auto compute_image_pass = graph.add_pass("Compute Image Pass");
    graph.use_image(compute_image_pass,
                    compute_output,
                    render::AccessKind::storage_image_write);
    const auto imgui_pass = graph.add_pass("Dear ImGui Overlay");
    graph.use_image(imgui_pass,
                    swapchain_image,
                    render::AccessKind::color_attachment_write);
    graph.use_image(
        imgui_pass, compute_output, render::AccessKind::sampled_read);
    graph.use_image(
        imgui_pass, path_trace_raw, render::AccessKind::sampled_read);
    graph.use_image(
        imgui_pass, path_trace_denoised, render::AccessKind::sampled_read);
    const auto present_pass = graph.add_pass("Present");
    graph.use_image(present_pass, swapchain_image, render::AccessKind::present);
    const auto compiled_graph = graph.compile();

    {
        const vk::ScopedCommandLabel frame_label{
            command_buffer, "Frame", 0.1F, 0.4F, 0.9F};

        {
            compiled_graph.emit_barriers_for_pass(command_buffer,
                                                  "Directional Shadow Pass");
            const vk::ScopedCommandLabel shadow_label{
                command_buffer, "Directional Shadow Pass", 0.6F, 0.5F, 0.1F};
            shadow_pass_.record(command_buffer, draws, shadow_data);
        }

        {
            const vk::ScopedCommandLabel clear_label{
                command_buffer, "HDR/Depth Clear Pass", 0.2F, 0.8F, 0.3F};
            compiled_graph.emit_barriers_for_pass(command_buffer,
                                                  "HDR/Depth Clear Pass");
            const auto clear_color =
                imgui_layer_->use_debug_clear_color()
                    ? imgui_layer_->debug_clear_color()
                    : passes::animated_clear_color(elapsed_seconds);
            clear_pass_.begin(command_buffer,
                              scene_color_image.view(),
                              VK_NULL_HANDLE,
                              extent,
                              clear_color);
            clear_pass_.end(command_buffer);
        }

        {
            compiled_graph.emit_barriers_for_pass(command_buffer,
                                                  "Skybox Pass");
            const vk::ScopedCommandLabel skybox_label{
                command_buffer, "Skybox Pass", 0.15F, 0.3F, 0.95F};
            skybox_pass_.record(command_buffer,
                                scene_color_image.view(),
                                extent,
                                frame,
                                environment_settings_.skybox_enabled);
        }

        {
            compiled_graph.emit_barriers_for_pass(command_buffer, "Mesh Pass");
            const vk::ScopedCommandLabel mesh_label{
                command_buffer, "Mesh Pass", 0.2F, 0.8F, 0.3F};
            const auto clear_color =
                imgui_layer_->use_debug_clear_color()
                    ? imgui_layer_->debug_clear_color()
                    : passes::animated_clear_color(elapsed_seconds);
            clear_pass_.begin(command_buffer,
                              scene_color_image.view(),
                              depth_image_.view(),
                              extent,
                              clear_color,
                              VK_ATTACHMENT_LOAD_OP_LOAD,
                              VK_ATTACHMENT_LOAD_OP_CLEAR);
            mesh_pass_.record(command_buffer, extent, frame, draws);
            clear_pass_.end(command_buffer);
        }

        {
            compiled_graph.emit_barriers_for_pass(command_buffer,
                                                  "Path Trace Pass");
            const vk::ScopedCommandLabel path_trace_label{
                command_buffer, "Path Trace Pass", 0.8F, 0.25F, 0.95F};
            path_trace_pass_.record(command_buffer, path_trace_settings_);
        }

        if (spacetime_enabled) {
            {
                compiled_graph.emit_barriers_for_pass(command_buffer,
                                                      "Spacetime Pass");
                const vk::ScopedCommandLabel spacetime_label{
                    command_buffer, "Spacetime Pass", 0.05F, 0.85F, 0.95F};
                spacetime_pass_.record(
                    command_buffer,
                    extent,
                    current_frame_,
                    path_trace_settings_.frame_index,
                    elapsed_seconds,
                    glm::inverse(camera_data.view_projection),
                    glm::vec3{camera_data.camera_position},
                    spacetime_settings_,
                    spacetime_black_hole_preset_,
                    spacetime_lens_projection(camera_data),
                    nbody_state_,
                    neutron_profile_);
            }
        }

        {
            compiled_graph.emit_barriers_for_pass(command_buffer,
                                                  "Bloom Extract Pass");
            const vk::ScopedCommandLabel bloom_label{
                command_buffer, "Bloom Extract Pass", 0.95F, 0.45F, 0.1F};
            bloom_pass_.record_extract(command_buffer, bloom_settings_);
        }

        {
            compiled_graph.emit_barriers_for_pass(command_buffer,
                                                  "Bloom Blur X Pass");
            const vk::ScopedCommandLabel bloom_label{
                command_buffer, "Bloom Blur X Pass", 0.95F, 0.6F, 0.1F};
            bloom_pass_.record_horizontal_blur(command_buffer, bloom_settings_);
        }

        {
            compiled_graph.emit_barriers_for_pass(command_buffer,
                                                  "Bloom Blur Y Pass");
            const vk::ScopedCommandLabel bloom_label{
                command_buffer, "Bloom Blur Y Pass", 0.95F, 0.7F, 0.1F};
            bloom_pass_.record_vertical_blur(command_buffer, bloom_settings_);
        }

        {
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

        if (render_particle_overlay) {
            compiled_graph.emit_barriers_for_pass(command_buffer,
                                                  "GPU Particle Update");
            const vk::ScopedCommandLabel particle_update_label{
                command_buffer, "GPU Particle Update", 1.0F, 0.45F, 0.1F};
            particle_pass_.record_update(
                command_buffer, particle_settings_, simulation_step);
        }

        if (render_particle_overlay) {
            compiled_graph.emit_barriers_for_pass(command_buffer,
                                                  "GPU Particle Render");
            const vk::ScopedCommandLabel particle_render_label{
                command_buffer, "GPU Particle Render", 1.0F, 0.55F, 0.15F};
            particle_pass_.record_render(
                command_buffer, image_view, extent, particle_settings_);
        }

        {
            compiled_graph.emit_barriers_for_pass(command_buffer,
                                                  "Compute Image Pass");
            const vk::ScopedCommandLabel compute_label{
                command_buffer, "Compute Image Pass", 0.1F, 0.7F, 0.95F};
            compute_image_pass_.record(
                command_buffer, elapsed_seconds, compute_image_settings_);
        }

        {
            compiled_graph.emit_barriers_for_pass(command_buffer,
                                                  "Dear ImGui Overlay");
            imgui_layer_->render(command_buffer, image_index);
        }

        compiled_graph.emit_barriers_for_pass(command_buffer, "Present");
    }

    check_vk(vkEndCommandBuffer(command_buffer),
             "Failed to end command buffer.");
}

} // namespace lg
