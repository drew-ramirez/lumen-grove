#include "render/ImGuiLayer.hpp"

#include "assets/AssetManager.hpp"
#include "core/Logger.hpp"
#include "core/PathText.hpp"
#include "render/DebugPlaygroundPanel.hpp"
#include "vk/DebugUtils.hpp"

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_vulkan.h>

#include <GLFW/glfw3.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace lg::render {
namespace {

constexpr float kDebugUiScale = 1.0F;

struct ImGuiVulkanLoaderData {
    VkInstance instance{VK_NULL_HANDLE};
    VkDevice device{VK_NULL_HANDLE};
};

void check_vk(VkResult result, const char* message)
{
    if (result != VK_SUCCESS) {
        throw std::runtime_error(message);
    }
}

void imgui_check_vk(VkResult result)
{
    check_vk(result, "Dear ImGui Vulkan backend call failed.");
}

[[nodiscard]] ImGui_ImplVulkan_PipelineInfo
imgui_pipeline_info(const VkFormat& color_format)
{
    ImGui_ImplVulkan_PipelineInfo pipeline_info{};
    pipeline_info.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
    pipeline_info.PipelineRenderingCreateInfo = VkPipelineRenderingCreateInfo{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
        .pNext = nullptr,
        .viewMask = 0,
        .colorAttachmentCount = 1,
        .pColorAttachmentFormats = &color_format,
        .depthAttachmentFormat = VK_FORMAT_UNDEFINED,
        .stencilAttachmentFormat = VK_FORMAT_UNDEFINED,
    };
    return pipeline_info;
}

PFN_vkVoidFunction load_imgui_vulkan_function(const char* function_name,
                                              void* user_data)
{
    const auto* loader_data =
        static_cast<const ImGuiVulkanLoaderData*>(user_data);
    if (std::strcmp(function_name, "vkCmdBeginRendering") == 0 ||
        std::strcmp(function_name, "vkCmdBeginRenderingKHR") == 0) {
        return reinterpret_cast<PFN_vkVoidFunction>(vkCmdBeginRendering);
    }
    if (std::strcmp(function_name, "vkCmdEndRendering") == 0 ||
        std::strcmp(function_name, "vkCmdEndRenderingKHR") == 0) {
        return reinterpret_cast<PFN_vkVoidFunction>(vkCmdEndRendering);
    }
    const auto load_device = [loader_data](const char* name) {
        return loader_data->device == VK_NULL_HANDLE
                   ? nullptr
                   : vkGetDeviceProcAddr(loader_data->device, name);
    };
    if (loader_data->device != VK_NULL_HANDLE) {
        if (auto* function = load_device(function_name); function != nullptr) {
            return function;
        }
        if (std::strcmp(function_name, "vkCmdBeginRenderingKHR") == 0) {
            return load_device("vkCmdBeginRendering");
        }
        if (std::strcmp(function_name, "vkCmdEndRenderingKHR") == 0) {
            return load_device("vkCmdEndRendering");
        }
    }
    return vkGetInstanceProcAddr(loader_data->instance, function_name);
}

[[nodiscard]] VkDescriptorPool create_imgui_descriptor_pool(VkDevice device)
{
    const std::array pool_sizes{
        VkDescriptorPoolSize{VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 32},
        VkDescriptorPoolSize{VK_DESCRIPTOR_TYPE_SAMPLER, 8},
        VkDescriptorPoolSize{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 32},
    };
    VkDescriptorPoolCreateInfo create_info{
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .pNext = nullptr,
        .flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT,
        .maxSets = 72,
        .poolSizeCount = static_cast<std::uint32_t>(pool_sizes.size()),
        .pPoolSizes = pool_sizes.data(),
    };

    VkDescriptorPool pool = VK_NULL_HANDLE;
    check_vk(vkCreateDescriptorPool(device, &create_info, nullptr, &pool),
             "Failed to create Dear ImGui descriptor pool.");
    return pool;
}

void remove_imgui_texture(VkDescriptorSet& descriptor) noexcept
{
    if (descriptor != VK_NULL_HANDLE) {
        ImGui_ImplVulkan_RemoveTexture(descriptor);
        descriptor = VK_NULL_HANDLE;
    }
}

} // namespace

ImGuiLayer::ImGuiLayer(const ImGuiLayerCreateInfo& create_info)
    : create_info_{create_info}
{
    if (create_info.window == nullptr ||
        create_info.instance == VK_NULL_HANDLE ||
        create_info.physical_device == VK_NULL_HANDLE ||
        create_info.device == VK_NULL_HANDLE ||
        create_info.queue == VK_NULL_HANDLE) {
        throw std::runtime_error(
            "Cannot initialize Dear ImGui with null handles.");
    }
    if (create_info.color_format == VK_FORMAT_UNDEFINED ||
        create_info.min_image_count < 2U ||
        create_info.image_count < create_info.min_image_count) {
        throw std::runtime_error("Invalid Dear ImGui swapchain configuration.");
    }

    try {
        descriptor_pool_ = create_imgui_descriptor_pool(create_info.device);
        vk::set_object_name(create_info.device,
                            VK_OBJECT_TYPE_DESCRIPTOR_POOL,
                            vk::object_handle(descriptor_pool_),
                            "Dear ImGui Descriptor Pool");
        IMGUI_CHECKVERSION();
        context_ = ImGui::CreateContext();
        auto& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        ImGui::StyleColorsDark();
        io.FontGlobalScale = kDebugUiScale;
        ImGui::GetStyle().ScaleAllSizes(kDebugUiScale);

        if (!ImGui_ImplGlfw_InitForVulkan(create_info.window, true)) {
            throw std::runtime_error(
                "Failed to initialize Dear ImGui GLFW backend.");
        }
        log().info("Dear ImGui GLFW backend initialized");

        ImGuiVulkanLoaderData loader_data{
            .instance = create_info.instance,
            .device = create_info.device,
        };
        if (!ImGui_ImplVulkan_LoadFunctions(
                VK_API_VERSION_1_3, load_imgui_vulkan_function, &loader_data)) {
            throw std::runtime_error(
                "Failed to load Dear ImGui Vulkan functions through volk.");
        }
        log().info("Dear ImGui Vulkan functions loaded");
        initialize_vulkan();
    } catch (...) {
        destroy();
        throw;
    }
}

void ImGuiLayer::initialize_vulkan()
{
    ImGui_ImplVulkan_InitInfo init_info{};
    init_info.ApiVersion = VK_API_VERSION_1_3;
    init_info.Instance = create_info_.instance;
    init_info.PhysicalDevice = create_info_.physical_device;
    init_info.Device = create_info_.device;
    init_info.QueueFamily = create_info_.queue_family;
    init_info.Queue = create_info_.queue;
    init_info.DescriptorPool = descriptor_pool_;
    init_info.MinImageCount = create_info_.min_image_count;
    init_info.ImageCount = create_info_.image_count;
    init_info.PipelineInfoMain = imgui_pipeline_info(create_info_.color_format);
    init_info.CheckVkResultFn = imgui_check_vk;
    init_info.UseDynamicRendering = true;
    if (!ImGui_ImplVulkan_Init(&init_info)) {
        throw std::runtime_error(
            "Failed to initialize Dear ImGui Vulkan backend.");
    }
    log().info("Dear ImGui Vulkan backend initialized");
}

ImGuiLayer::~ImGuiLayer()
{
    destroy();
}

void ImGuiLayer::begin_frame()
{
    if (context_ == nullptr) {
        return;
    }
    ImGui_ImplVulkan_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    const auto toggle = [](ImGuiKey key, bool& open) {
        if (ImGui::IsKeyPressed(key, false)) {
            open = !open;
        }
    };
    toggle(ImGuiKey_F1, show_tools_);
    toggle(ImGuiKey_F2, show_hud_);
    toggle(ImGuiKey_F3, show_scene_);
    toggle(ImGuiKey_F4, show_profiler_);
    toggle(ImGuiKey_F5, show_rendering_);
    toggle(ImGuiKey_F6, show_assets_);
    if (create_info_.playground_ui) {
        toggle(ImGuiKey_F7, show_playground_);
    }
    if (show_tools_) {
        ImGui::SetNextWindowPos({16, 64}, ImGuiCond_FirstUseEver);
        if (ImGui::Begin("Debug tools",
                         &show_tools_,
                         ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::Checkbox("Performance HUD  F2", &show_hud_);
            ImGui::Checkbox("Scene inspector  F3", &show_scene_);
            ImGui::Checkbox("Profiler  F4", &show_profiler_);
            ImGui::Checkbox("Rendering  F5", &show_rendering_);
            ImGui::Checkbox("Assets  F6", &show_assets_);
            if (create_info_.playground_ui) {
                ImGui::Checkbox("Playground  F7", &show_playground_);
            }
        }
        ImGui::End();
    }
}

void ImGuiLayer::set_shadow_debug_image(VkSampler sampler,
                                        VkImageView image_view,
                                        VkImageLayout image_layout)
{
    set_debug_image(
        shadow_debug_descriptor_, sampler, image_view, image_layout);
}

void ImGuiLayer::set_compute_debug_image(VkSampler sampler,
                                         VkImageView image_view,
                                         VkImageLayout image_layout)
{
    set_debug_image(
        compute_debug_descriptor_, sampler, image_view, image_layout);
}

void ImGuiLayer::set_debug_image(VkDescriptorSet& descriptor,
                                 VkSampler sampler,
                                 VkImageView image_view,
                                 VkImageLayout image_layout)
{
    if (context_ == nullptr) {
        return;
    }
    const auto replacement =
        ImGui_ImplVulkan_AddTexture(sampler, image_view, image_layout);
    remove_imgui_texture(descriptor);
    descriptor = replacement;
}

void ImGuiLayer::set_path_trace_debug_images(VkSampler sampler,
                                             VkImageView raw_view,
                                             VkImageView denoised_view,
                                             VkImageLayout image_layout)
{
    set_debug_image(
        path_trace_raw_descriptor_, sampler, raw_view, image_layout);
    set_debug_image(
        path_trace_denoised_descriptor_, sampler, denoised_view, image_layout);
}

namespace {

enum RenderingView { lit, normals, shadow_map, bloom_map, hdr };

void draw_texture(VkDescriptorSet set, const ImVec2& size)
{
    if (set != VK_NULL_HANDLE) {
        ImGui::Image(
            static_cast<ImTextureID>(reinterpret_cast<std::uintptr_t>(set)),
            size);
    }
}

void spacetime_tools(spacetime::SpacetimeSettings& settings)
{
    using spacetime::SpacetimeDemoMode;
    constexpr const char* modes[] = {
        "Off", "Lensing", "Black hole", "N-body", "Neutron star"};
    auto mode = static_cast<int>(settings.mode);
    if (ImGui::Combo("Spacetime", &mode, modes, IM_ARRAYSIZE(modes))) {
        settings = spacetime::make_spacetime_demo_settings(
            static_cast<SpacetimeDemoMode>(mode));
    }
    if (!spacetime::is_spacetime_enabled(settings.mode)) {
        return;
    }

    ImGui::SliderFloat(
        "Starfield brightness", &settings.starfield_brightness, 0.0F, 4.0F);
    if (settings.mode == SpacetimeDemoMode::lensing) {
        ImGui::SliderFloat(
            "Einstein radius", &settings.lensing_einstein_radius, 0.0F, 1.0F);
        ImGui::SliderFloat(
            "External shear", &settings.lensing_external_shear, -0.45F, 0.45F);
        ImGui::SliderFloat(
            "Source speed", &settings.lensing_source_speed, 0.0F, 4.0F);
    }
    if (settings.mode == SpacetimeDemoMode::blackhole) {
        constexpr const char* quality_modes[] = {"Low", "Balanced", "High"};
        int quality = static_cast<int>(settings.quality_mode);
        if (ImGui::Combo("Quality",
                         &quality,
                         quality_modes,
                         IM_ARRAYSIZE(quality_modes))) {
            settings.quality_mode =
                static_cast<spacetime::SpacetimeQualityMode>(quality);
        }
        ImGui::SliderFloat(
            "Disk brightness", &settings.disk_brightness, 0.0F, 8.0F);
        ImGui::SliderFloat(
            "Observer velocity", &settings.observer_velocity, -0.95F, 0.95F);
        ImGui::SliderFloat("Disk density", &settings.disk_density, 0.0F, 4.0F);
        ImGui::SliderFloat(
            "Disk inclination", &settings.disk_inclination, -1.25F, 1.25F);
        ImGui::SliderFloat(
            "Disk flow speed", &settings.disk_flow_speed, 0.0F, 4.0F);
        ImGui::Checkbox("Redshift", &settings.redshift_enabled);
        ImGui::Checkbox("Doppler", &settings.doppler_enabled);
    }
    if (settings.mode == SpacetimeDemoMode::neutron_star) {
        ImGui::SliderFloat(
            "Rotation (Hz)", &settings.neutron_rotation_hz, 0.0F, 10.0F);
        ImGui::SliderFloat("Magnetic tilt (rad)",
                           &settings.neutron_magnetic_obliquity,
                           0.0F,
                           1.57F);
        ImGui::SliderFloat(
            "Beam brightness", &settings.neutron_beam_brightness, 0.0F, 4.0F);
    }
    settings = spacetime::clamp_spacetime_settings(settings);
}

} // namespace

void ImGuiLayer::build_rendering_panel(ToneMapSettings& tone_map,
                                       BloomSettings& bloom,
                                       ShadowSettings& shadows,
                                       EnvironmentSettings& environment,
                                       rt::PathTraceSettings& path_trace,
                                       spacetime::SpacetimeSettings& spacetime,
                                       MaterialGpuData* preview_material)
{
    if (!show_rendering_) {
        return;
    }
    const auto origin = ImGui::GetMainViewport()->WorkPos;
    ImGui::SetNextWindowPos({origin.x + 16, origin.y + 88},
                            ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize({320, 440}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Rendering", &show_rendering_)) {
        ImGui::SliderFloat("Exposure", &tone_map.exposure, 0.05F, 8.0F);
        ImGui::Checkbox("Shadows", &shadows.enabled);
        ImGui::Checkbox("Bloom", &bloom.enabled);
        if (bloom.enabled) {
            ImGui::SliderFloat("Bloom intensity", &bloom.intensity, 0.0F, 4.0F);
        }
        ImGui::Checkbox("Skybox", &environment.skybox_enabled);
        ImGui::Checkbox("Environment lighting", &environment.ibl_enabled);
        if (environment.ibl_enabled) {
            ImGui::SliderFloat("Environment intensity",
                               &environment.ibl_intensity,
                               0.0F,
                               2.0F);
        }

        constexpr const char* views[] = {
            "Lit", "Normals", "Shadow map", "Bloom", "HDR color"};
        if (ImGui::Combo(
                "View", &rendering_view_, views, IM_ARRAYSIZE(views))) {
            tone_map.debug_mode = static_cast<int>(
                rendering_view_ == bloom_map ? ToneMapDebugMode::bloom
                : rendering_view_ == hdr     ? ToneMapDebugMode::hdr_scene
                                             : ToneMapDebugMode::final_color);
        }
        if (rendering_view_ == shadow_map) {
            ImGui::SliderFloat(
                "Shadow depth bias", &shadows.depth_bias, 0.0F, 0.02F, "%.5f");
            draw_texture(shadow_debug_descriptor_, {192, 192});
        }
        if (preview_material && ImGui::CollapsingHeader("Preview material")) {
            ImGui::ColorEdit4("Base color", &preview_material->base_color.x);
            ImGui::SliderFloat(
                "Metallic", &preview_material->pbr_factors.x, 0.0F, 1.0F);
            ImGui::SliderFloat(
                "Roughness", &preview_material->pbr_factors.y, 0.04F, 1.0F);
            ImGui::ColorEdit3("Emissive", &preview_material->emissive.x);
        }
        spacetime_tools(spacetime);
        ImGui::Checkbox("Path tracing preview", &path_trace.enabled);
        if (path_trace.enabled) {
            ImGui::Checkbox("Denoise", &path_trace.denoise_enabled);
            int bounces = static_cast<int>(path_trace.max_bounces);
            if (ImGui::SliderInt("Bounces", &bounces, 1, 12)) {
                path_trace.max_bounces = static_cast<std::uint32_t>(bounces);
            }
            draw_texture(path_trace.denoise_enabled
                             ? path_trace_denoised_descriptor_
                             : path_trace_raw_descriptor_,
                         {240, 135});
        }
    }
    ImGui::End();
}

MaterialDebugMode ImGuiLayer::material_debug_mode() const noexcept
{
    return rendering_view_ == normals ? MaterialDebugMode::normals
                                      : MaterialDebugMode::lit;
}

void ImGuiLayer::build_profiler_panel(const RendererStats& stats)
{
    profiler_.draw(show_hud_, show_profiler_, stats);
}

void ImGuiLayer::build_scene_panel(scene::SceneWorld& scene,
                                   const CameraGpuData& camera,
                                   VkExtent2D extent,
                                   double elapsed_seconds,
                                   std::span<const scene::WorldTransform> poses,
                                   bool edit_lights)
{
    inspector_.draw(show_scene_,
                    scene,
                    camera,
                    extent,
                    elapsed_seconds,
                    poses,
                    edit_lights);
}

std::optional<WorkspaceAction>
ImGuiLayer::build_workspace(WorkspaceMode mode,
                            scene::SceneWorld& scene,
                            std::string_view scene_label,
                            std::string_view version,
                            std::string_view error,
                            std::string_view status,
                            bool unsaved)
{
    return workspace_panel_.draw(
        mode, scene, scene_label, version, error, status, unsaved);
}

bool ImGuiLayer::consume_workspace_edit() noexcept
{
    return workspace_panel_.consume_modified();
}

void ImGuiLayer::on_scene_replaced() noexcept
{
    inspector_.reset_selection();
    workspace_panel_.reset_selection();
    asset_snapshot_.reset();
}

void ImGuiLayer::build_assets_panel(const assets::AssetManager& assets)
{
    if (!show_assets_) {
        asset_snapshot_.reset();
        return;
    }
    const auto* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos({viewport->WorkPos.x + viewport->WorkSize.x * 0.5F,
                             viewport->WorkPos.y + 80},
                            ImGuiCond_FirstUseEver,
                            {0.5F, 0.0F});
    ImGui::SetNextWindowSize({520, 320}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Assets", &show_assets_)) {
        const bool refresh = ImGui::Button("Refresh");
        if (refresh || !asset_snapshot_) {
            asset_snapshot_ = std::make_unique<assets::AssetDebugSnapshot>(
                assets.debug_snapshot());
        }
        if (ImGui::BeginTable("assets",
                              3,
                              ImGuiTableFlags_Resizable |
                                  ImGuiTableFlags_RowBg)) {
            ImGui::TableSetupColumn("Type");
            ImGui::TableSetupColumn("Name");
            ImGui::TableSetupColumn("Source");
            ImGui::TableHeadersRow();
            for (const auto& record : asset_snapshot_->records) {
                if (!record.alive) {
                    continue;
                }
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                const auto kind = assets::asset_kind_name(record.kind);
                ImGui::TextUnformatted(kind.data(), kind.data() + kind.size());
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(record.name.c_str());
                ImGui::TableNextColumn();
                if (!record.source_path.empty()) {
                    ImGui::TextUnformatted(
                        path_utf8(record.source_path).c_str());
                }
            }
            ImGui::EndTable();
        }
    }
    ImGui::End();
}

void ImGuiLayer::build_playground_panel(
    compute::ComputeImageSettings& compute_image,
    compute::ParticleSimSettings& particles,
    compute::SimulationControls& simulation)
{
    if (create_info_.playground_ui) {
        lg::render::build_playground_panel(show_playground_,
                                           compute_image,
                                           particles,
                                           simulation,
                                           compute_debug_descriptor_);
    }
}

void ImGuiLayer::build_player_controls(bool preview,
                                       std::string_view room_name,
                                       bool switch_in_reach,
                                       std::string_view exit_error)
{
    const auto origin = ImGui::GetMainViewport()->WorkPos;
    ImGui::SetNextWindowPos({origin.x + 16.0F, origin.y + 16.0F});
    constexpr auto flags =
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoInputs;
    ImGui::Begin("Player Controls", nullptr, flags);
    if (!room_name.empty()) {
        ImGui::TextUnformatted(room_name.data(),
                               room_name.data() + room_name.size());
    }
    ImGui::TextUnformatted(preview ? "WASD  Move    Esc  Stop"
                                   : "WASD  Move    Esc  Close");
    if (switch_in_reach) {
        ImGui::TextUnformatted("E  Use switch");
    }
    if (!exit_error.empty()) {
        ImGui::TextUnformatted(exit_error.data(),
                               exit_error.data() + exit_error.size());
    }
    ImGui::End();
}

void ImGuiLayer::render(VkCommandBuffer command_buffer,
                        VkImageView image_view,
                        VkExtent2D extent)
{
    if (context_ == nullptr) {
        return;
    }
    ImGui::Render();
    const vk::ScopedCommandLabel label{
        command_buffer, "Dear ImGui Overlay", 0.9F, 0.7F, 0.2F};
    const VkRenderingAttachmentInfo color_attachment{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .pNext = nullptr,
        .imageView = image_view,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .resolveMode = VK_RESOLVE_MODE_NONE,
        .resolveImageView = VK_NULL_HANDLE,
        .resolveImageLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        .loadOp = VK_ATTACHMENT_LOAD_OP_LOAD,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = VkClearValue{},
    };
    const VkRenderingInfo rendering_info{
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .pNext = nullptr,
        .flags = 0,
        .renderArea = VkRect2D{.offset = VkOffset2D{}, .extent = extent},
        .layerCount = 1,
        .viewMask = 0,
        .colorAttachmentCount = 1,
        .pColorAttachments = &color_attachment,
        .pDepthAttachment = nullptr,
        .pStencilAttachment = nullptr,
    };
    vkCmdBeginRendering(command_buffer, &rendering_info);
    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), command_buffer);
    vkCmdEndRendering(command_buffer);
}

void ImGuiLayer::clear_debug_images() noexcept
{
    remove_imgui_texture(shadow_debug_descriptor_);
    remove_imgui_texture(compute_debug_descriptor_);
    remove_imgui_texture(path_trace_raw_descriptor_);
    remove_imgui_texture(path_trace_denoised_descriptor_);
}

void ImGuiLayer::on_swapchain_recreated(VkFormat color_format,
                                        std::uint32_t image_count)
{
    if (context_ == nullptr) {
        return;
    }
    if (color_format == VK_FORMAT_UNDEFINED ||
        image_count < create_info_.min_image_count) {
        throw std::runtime_error("Invalid Dear ImGui swapchain configuration.");
    }

    const bool format_changed = color_format != create_info_.color_format;
    create_info_.color_format = color_format;
    if (image_count != create_info_.image_count) {
        // The backend sizes its render buffer ring at initialization.
        clear_debug_images();
        ImGui_ImplVulkan_Shutdown();
        create_info_.image_count = image_count;
        initialize_vulkan();
    } else if (format_changed) {
        const auto pipeline_info =
            imgui_pipeline_info(create_info_.color_format);
        ImGui_ImplVulkan_CreateMainPipeline(&pipeline_info);
    }
}

bool ImGuiLayer::wants_keyboard() const noexcept
{
    return context_ != nullptr && ImGui::GetIO().WantCaptureKeyboard;
}

bool ImGuiLayer::wants_mouse() const noexcept
{
    return context_ != nullptr && ImGui::GetIO().WantCaptureMouse;
}

void ImGuiLayer::destroy() noexcept
{
    if (context_ != nullptr) {
        const auto& io = ImGui::GetIO();
        if (io.BackendRendererUserData != nullptr) {
            clear_debug_images();
            ImGui_ImplVulkan_Shutdown();
        }
        if (io.BackendPlatformUserData != nullptr) {
            ImGui_ImplGlfw_Shutdown();
        }
        ImGui::DestroyContext(context_);
        context_ = nullptr;
    }
    if (descriptor_pool_ != VK_NULL_HANDLE) {
        vkDestroyDescriptorPool(create_info_.device, descriptor_pool_, nullptr);
        descriptor_pool_ = VK_NULL_HANDLE;
    }
}

} // namespace lg::render
