#include "render/ImGuiLayer.hpp"

#include "assets/AssetManager.hpp"
#include "core/Logger.hpp"
#include "render/LightGizmos.hpp"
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

constexpr float kDebugUiScale = 2.0F;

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
imgui_pipeline_info(VkRenderPass render_pass)
{
    ImGui_ImplVulkan_PipelineInfo pipeline_info{};
    pipeline_info.RenderPass = render_pass;
    pipeline_info.Subpass = 0;
    pipeline_info.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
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

[[nodiscard]] ImU32 light_color(glm::vec3 color, float alpha)
{
    const auto clamped = glm::clamp(color, glm::vec3{0.0F}, glm::vec3{1.0F});
    return ImGui::ColorConvertFloat4ToU32(
        ImVec4{clamped.r, clamped.g, clamped.b, alpha});
}

} // namespace

ImGuiLayer::ImGuiLayer(const ImGuiLayerCreateInfo& create_info)
    : device_{create_info.device}
{
    if (create_info.window == nullptr ||
        create_info.instance == VK_NULL_HANDLE ||
        create_info.physical_device == VK_NULL_HANDLE ||
        create_info.device == VK_NULL_HANDLE ||
        create_info.queue == VK_NULL_HANDLE) {
        throw std::runtime_error(
            "Cannot initialize Dear ImGui with null handles.");
    }

    bool imgui_context_created = false;
    try {
        descriptor_pool_ = create_imgui_descriptor_pool(device_);
        vk::set_object_name(device_,
                            VK_OBJECT_TYPE_DESCRIPTOR_POOL,
                            vk::object_handle(descriptor_pool_),
                            "Dear ImGui Descriptor Pool");
        create_render_pass(create_info.color_format);
        create_framebuffers(create_info.extent, create_info.image_views);

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        imgui_context_created = true;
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

        ImGui_ImplVulkan_InitInfo init_info{};
#if IMGUI_VERSION_NUM >= 19200
        init_info.ApiVersion = VK_API_VERSION_1_3;
#endif
        init_info.Instance = create_info.instance;
        init_info.PhysicalDevice = create_info.physical_device;
        init_info.Device = create_info.device;
        init_info.QueueFamily = create_info.queue_family;
        init_info.Queue = create_info.queue;
        init_info.DescriptorPool = descriptor_pool_;
        init_info.MinImageCount = create_info.min_image_count;
        init_info.ImageCount = create_info.image_count;
        init_info.CheckVkResultFn = imgui_check_vk;
        init_info.UseDynamicRendering = false;
#if IMGUI_VERSION_NUM >= 19200
        init_info.PipelineInfoMain = imgui_pipeline_info(render_pass_);
#else
        init_info.RenderPass = render_pass_;
        init_info.Subpass = 0;
        init_info.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
#endif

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
        if (!ImGui_ImplVulkan_Init(&init_info)) {
            throw std::runtime_error(
                "Failed to initialize Dear ImGui Vulkan backend.");
        }
        log().info("Dear ImGui Vulkan backend initialized");

        initialized_ = true;
    } catch (...) {
        if (imgui_context_created) {
            auto& io = ImGui::GetIO();
            if (io.BackendRendererUserData != nullptr) {
                ImGui_ImplVulkan_Shutdown();
            }
            if (io.BackendPlatformUserData != nullptr) {
                ImGui_ImplGlfw_Shutdown();
            }
            ImGui::DestroyContext();
        }
        destroy_framebuffers();
        destroy_render_pass();
        if (descriptor_pool_ != VK_NULL_HANDLE) {
            vkDestroyDescriptorPool(device_, descriptor_pool_, nullptr);
            descriptor_pool_ = VK_NULL_HANDLE;
        }
        throw;
    }
}

ImGuiLayer::~ImGuiLayer()
{
    destroy();
}

void ImGuiLayer::begin_frame()
{
    if (!initialized_) {
        return;
    }
    ImGui_ImplVulkan_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
}

void ImGuiLayer::set_shadow_debug_image(VkSampler sampler,
                                        VkImageView image_view,
                                        VkImageLayout image_layout)
{
    if (!initialized_ || shadow_debug_descriptor_ != VK_NULL_HANDLE) {
        return;
    }
    shadow_debug_descriptor_ =
        ImGui_ImplVulkan_AddTexture(sampler, image_view, image_layout);
}

void ImGuiLayer::set_bloom_debug_image(VkSampler sampler,
                                       VkImageView image_view,
                                       VkImageLayout image_layout)
{
    if (!initialized_) {
        return;
    }
    if (bloom_debug_descriptor_ != VK_NULL_HANDLE) {
        ImGui_ImplVulkan_RemoveTexture(bloom_debug_descriptor_);
        bloom_debug_descriptor_ = VK_NULL_HANDLE;
    }
    bloom_debug_descriptor_ =
        ImGui_ImplVulkan_AddTexture(sampler, image_view, image_layout);
}

void ImGuiLayer::set_compute_debug_image(VkSampler sampler,
                                         VkImageView image_view,
                                         VkImageLayout image_layout)
{
    if (!initialized_) {
        return;
    }
    if (compute_debug_descriptor_ != VK_NULL_HANDLE) {
        ImGui_ImplVulkan_RemoveTexture(compute_debug_descriptor_);
        compute_debug_descriptor_ = VK_NULL_HANDLE;
    }
    compute_debug_descriptor_ =
        ImGui_ImplVulkan_AddTexture(sampler, image_view, image_layout);
}

void ImGuiLayer::set_path_trace_debug_images(VkSampler sampler,
                                             VkImageView raw_view,
                                             VkImageView denoised_view,
                                             VkImageLayout image_layout)
{
    if (!initialized_) {
        return;
    }
    if (path_trace_raw_descriptor_ != VK_NULL_HANDLE) {
        ImGui_ImplVulkan_RemoveTexture(path_trace_raw_descriptor_);
        path_trace_raw_descriptor_ = VK_NULL_HANDLE;
    }
    if (path_trace_denoised_descriptor_ != VK_NULL_HANDLE) {
        ImGui_ImplVulkan_RemoveTexture(path_trace_denoised_descriptor_);
        path_trace_denoised_descriptor_ = VK_NULL_HANDLE;
    }
    path_trace_raw_descriptor_ =
        ImGui_ImplVulkan_AddTexture(sampler, raw_view, image_layout);
    path_trace_denoised_descriptor_ =
        ImGui_ImplVulkan_AddTexture(sampler, denoised_view, image_layout);
}

void ImGuiLayer::build_debug_panel(
    const RendererStats& stats,
    std::span<DirectionalLight> directional_lights,
    std::span<PointLight> point_lights,
    MaterialGpuData& material_data,
    ToneMapSettings& tone_map_settings,
    BloomSettings& bloom_settings,
    compute::ComputeImageSettings& compute_settings,
    const compute::ComputeImageStats& compute_stats,
    rt::PathTraceSettings& path_trace_settings,
    const compute::ComputeImageStats& path_trace_stats,
    spacetime::SpacetimeSettings& spacetime_settings,
    const compute::ComputeQueueStats& compute_queue_stats,
    compute::AsyncComputeSettings& async_compute_settings,
    const compute::AsyncComputeDecision& async_compute_decision,
    compute::BufferUpdateSettings& buffer_settings,
    const compute::BufferUpdateStats& buffer_stats,
    compute::SimulationControls& simulation_controls,
    const compute::SimulationDebugCounters& simulation_counters,
    compute::ParticleSimSettings& particle_settings,
    const compute::ParticleRenderStats& particle_stats,
    compute::SpatialHashSettings& spatial_hash_settings,
    const compute::SpatialHashDebugStats& spatial_hash_stats,
    compute::BoidSettings& boid_settings,
    compute::BoidRenderSettings& boid_render_settings,
    const compute::BoidRenderStats& boid_render_stats,
    compute::ClothSettings& cloth_settings,
    compute::ClothSolveSettings& cloth_solve_settings,
    compute::ClothRenderSettings& cloth_render_settings,
    const compute::ClothRenderStats& cloth_render_stats,
    compute::TerrainSettings& terrain_settings,
    compute::TerrainRenderSettings& terrain_render_settings,
    const compute::TerrainRenderStats& terrain_render_stats,
    compute::FieldSettings& field_settings,
    compute::FieldSimulationSettings& field_simulation_settings,
    compute::FieldBrushSettings& field_brush_settings,
    const compute::FieldDisplayStats& field_display_stats,
    const compute::FieldBrushStats& field_brush_stats,
    EnvironmentSettings& environment_settings,
    ShadowSettings& shadow_settings,
    AdvancedRasterSettings& advanced_raster_settings,
    const assets::AssetDebugSnapshot& asset_snapshot)
{
    if (!initialized_ || !show_stats_) {
        return;
    }

    ImGui::Begin("Renderer", &show_stats_, ImGuiWindowFlags_AlwaysAutoResize);
    ImGui::Text("Frame %.2f ms (%.1f FPS)", stats.frame_time_ms, stats.fps);
    ImGui::Text("Swapchain %ux%u, %zu images",
                stats.swapchain_extent.width,
                stats.swapchain_extent.height,
                stats.swapchain_image_count);
    ImGui::Text("Format %d", static_cast<int>(stats.swapchain_format));
    ImGui::Text("HDR format %d", static_cast<int>(stats.hdr_color_format));
    ImGui::Text("Draws %u submitted / %u logical",
                stats.submitted_draw_count,
                stats.draw_count);
    ImGui::Text("Instances %u visible / %u total",
                stats.visible_instance_count,
                stats.instance_count);
    if (stats.scene_primitive_count > 0U) {
        ImGui::Text("glTF scene %u primitives, %u materials, %u textures",
                    stats.scene_primitive_count,
                    stats.scene_material_count,
                    stats.scene_texture_count);
    }
    ImGui::Text("GPU frame %.2f ms, timed passes %u",
                stats.gpu_frame_time_ms,
                stats.gpu_timed_pass_count);
    ImGui::Text("Lights %u directional, %u point",
                stats.directional_light_count,
                stats.point_light_count);
    ImGui::Text("Texture mips %u", stats.texture_mip_levels);
    ImGui::Text("Shadow map %u%s",
                stats.shadow_resolution,
                stats.shadows_enabled ? "" : " disabled");
    ImGui::Text("Bloom %ux%u%s",
                stats.bloom_extent.width,
                stats.bloom_extent.height,
                stats.bloom_enabled ? "" : " disabled");
    ImGui::Text(
        "Assets %zu, pipelines %zu", stats.asset_count, stats.pipeline_count);
    ImGui::Text("GPU estimate %.2f MiB",
                static_cast<double>(stats.estimated_gpu_bytes) /
                    (1024.0 * 1024.0));
    ImGui::Separator();
    ImGui::Checkbox("Debug clear color", &use_debug_clear_color_);
    ImGui::BeginDisabled(!use_debug_clear_color_);
    ImGui::ColorEdit3("Clear color", debug_clear_color_.data());
    ImGui::EndDisabled();

    if (ImGui::CollapsingHeader("Lights", ImGuiTreeNodeFlags_DefaultOpen)) {
        for (std::size_t index = 0; index < directional_lights.size();
             ++index) {
            auto& light = directional_lights[index];
            ImGui::PushID(static_cast<int>(index));
            ImGui::SeparatorText(
                ("Directional " + std::to_string(index + 1U)).c_str());
            ImGui::SliderFloat3("Direction", &light.direction.x, -1.0F, 1.0F);
            ImGui::ColorEdit3("Color", &light.color.x);
            ImGui::SliderFloat("Intensity", &light.intensity, 0.0F, 8.0F);
            ImGui::PopID();
        }

        for (std::size_t index = 0; index < point_lights.size(); ++index) {
            auto& light = point_lights[index];
            ImGui::PushID(static_cast<int>(index + directional_lights.size()));
            ImGui::SeparatorText(
                ("Point " + std::to_string(index + 1U)).c_str());
            ImGui::SliderFloat3("Position", &light.position.x, -6.0F, 6.0F);
            ImGui::ColorEdit3("Color", &light.color.x);
            ImGui::SliderFloat("Intensity", &light.intensity, 0.0F, 12.0F);
            ImGui::SliderFloat("Radius", &light.radius, 0.1F, 12.0F);
            ImGui::PopID();
        }
    }

    if (ImGui::CollapsingHeader("Material", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::ColorEdit4("Base color", &material_data.base_color.x);
        ImGui::SliderFloat(
            "Metallic", &material_data.pbr_factors.x, 0.0F, 1.0F);
        ImGui::SliderFloat(
            "Roughness", &material_data.pbr_factors.y, 0.04F, 1.0F);
        ImGui::ColorEdit3("Emissive", &material_data.emissive.x);
        const char* debug_modes[] = {"Lit",
                                     "Normals",
                                     "Tangents",
                                     "Bitangents",
                                     "Base color",
                                     "Metallic",
                                     "Roughness",
                                     "Occlusion",
                                     "Emissive",
                                     "Alpha",
                                     "Tangent handedness",
                                     "UV0"};
        int debug_mode = static_cast<int>(material_data.pbr_factors.w);
        if (ImGui::Combo("Debug view", &debug_mode, debug_modes, 12)) {
            material_data.pbr_factors.w = static_cast<float>(debug_mode);
        }
    }

    if (ImGui::CollapsingHeader("Post", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::SliderFloat(
            "Exposure", &tone_map_settings.exposure, 0.05F, 8.0F);
        const char* debug_modes[] = {"Final", "HDR scene", "Bloom"};
        ImGui::Combo(
            "Tone debug", &tone_map_settings.debug_mode, debug_modes, 3);
        tone_map_settings = clamp_tone_map_settings(tone_map_settings);

        ImGui::SeparatorText("Bloom");
        ImGui::Checkbox("Bloom enabled", &bloom_settings.enabled);
        ImGui::SliderFloat("Threshold", &bloom_settings.threshold, 0.0F, 16.0F);
        ImGui::SliderFloat("Intensity", &bloom_settings.intensity, 0.0F, 4.0F);
        ImGui::SliderFloat("Radius", &bloom_settings.radius, 0.5F, 8.0F);
        ImGui::Checkbox("Bloom debug image", &show_bloom_debug_);
        bloom_settings = clamp_bloom_settings(bloom_settings);
        if (show_bloom_debug_ && bloom_debug_descriptor_ != VK_NULL_HANDLE) {
            const auto texture_id = static_cast<ImTextureID>(
                reinterpret_cast<std::uintptr_t>(bloom_debug_descriptor_));
            ImGui::Image(texture_id, ImVec2{192.0F, 108.0F});
        }

        ImGui::SeparatorText("Environment");
        ImGui::Checkbox("Skybox", &environment_settings.skybox_enabled);
        ImGui::Checkbox("IBL", &environment_settings.ibl_enabled);
        ImGui::SliderFloat(
            "IBL intensity", &environment_settings.ibl_intensity, 0.0F, 2.0F);
    }

    if (ImGui::CollapsingHeader("Compute", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("First image dispatch", &compute_settings.enabled);
        int debug_mode = static_cast<int>(compute_settings.debug_mode);
        const char* compute_modes[] = {"Gradient", "Difference"};
        if (ImGui::Combo("Image mode", &debug_mode, compute_modes, 2)) {
            compute_settings.debug_mode =
                static_cast<std::uint32_t>(std::max(debug_mode, 0));
        }
        const char* queue_mode = compute_queue_stats.dedicated_compute_available
                                     ? "dedicated compute available"
                                     : "graphics/compute shared";
        ImGui::Text("Queue %s", queue_mode);
        ImGui::Text("Queue families graphics %u, compute %u",
                    compute_queue_stats.graphics_family,
                    compute_queue_stats.compute_family);
        ImGui::Checkbox("Async compute", &async_compute_settings.requested);
        const char* async_mode = async_compute_decision.enabled
                                     ? "enabled"
                                     : "single-queue fallback";
        const char* sync_plan =
            async_compute_decision.sync_plan ==
                    compute::AsyncComputeSyncPlan::timeline_semaphore_handoff
                ? "timeline semaphore"
                : "queue ordering";
        ImGui::Text("Async %s, sync %s", async_mode, sync_plan);
        ImGui::Text("Image %ux%u format %d",
                    compute_stats.extent.width,
                    compute_stats.extent.height,
                    static_cast<int>(compute_stats.format));
        ImGui::Text("Local %ux%ux%u, groups %ux%ux%u",
                    compute_stats.local_size.x,
                    compute_stats.local_size.y,
                    compute_stats.local_size.z,
                    compute_stats.groups.x,
                    compute_stats.groups.y,
                    compute_stats.groups.z);
        ImGui::Text("Storage format %s",
                    compute_stats.storage_format_supported ? "supported"
                                                           : "unsupported");
        ImGui::Checkbox("Compute debug image", &show_compute_debug_);
        if (show_compute_debug_ &&
            compute_debug_descriptor_ != VK_NULL_HANDLE) {
            const auto texture_id = static_cast<ImTextureID>(
                reinterpret_cast<std::uintptr_t>(compute_debug_descriptor_));
            ImGui::Image(texture_id, ImVec2{192.0F, 108.0F});
        }

        ImGui::SeparatorText("Path tracing");
        ImGui::Checkbox("Path trace dispatch", &path_trace_settings.enabled);
        ImGui::Checkbox("Denoise preview",
                        &path_trace_settings.denoise_enabled);
        ImGui::Checkbox("Show raw path output",
                        &path_trace_settings.show_raw_output);
        int path_bounces = static_cast<int>(path_trace_settings.max_bounces);
        ImGui::SliderInt("Path bounces", &path_bounces, 1, 12);
        path_trace_settings.max_bounces =
            static_cast<std::uint32_t>(std::max(path_bounces, 1));
        int denoise_radius =
            static_cast<int>(path_trace_settings.denoise_radius);
        ImGui::SliderInt("Denoise radius", &denoise_radius, 0, 8);
        path_trace_settings.denoise_radius =
            static_cast<std::uint32_t>(std::clamp(denoise_radius, 0, 8));
        int path_debug = static_cast<int>(path_trace_settings.debug_mode);
        const char* path_debug_modes[] = {
            "None", "RNG", "Pixel hash", "Hemisphere Z"};
        if (ImGui::Combo("Path debug", &path_debug, path_debug_modes, 4)) {
            path_trace_settings.debug_mode =
                static_cast<rt::PathTraceSamplingDebugMode>(path_debug);
        }
        ImGui::Checkbox("Direct light",
                        &path_trace_settings.direct_light_sampling);
        ImGui::Checkbox("MIS",
                        &path_trace_settings.multiple_importance_sampling);
        ImGui::Text("Path image %ux%u, samples %u",
                    path_trace_stats.extent.width,
                    path_trace_stats.extent.height,
                    path_trace_settings.accumulated_samples);
        ImGui::Checkbox("Path trace debug image", &show_path_trace_debug_);
        if (show_path_trace_debug_) {
            const VkDescriptorSet descriptor =
                path_trace_settings.show_raw_output
                    ? path_trace_raw_descriptor_
                    : path_trace_denoised_descriptor_;
            if (descriptor != VK_NULL_HANDLE) {
                const auto texture_id = static_cast<ImTextureID>(
                    reinterpret_cast<std::uintptr_t>(descriptor));
                ImGui::Image(texture_id, ImVec2{192.0F, 108.0F});
            }
        }

        ImGui::SeparatorText("Spacetime");
        int spacetime_mode = static_cast<int>(spacetime_settings.mode);
        const char* spacetime_modes[] = {
            "None", "Lensing", "Black hole", "N-body", "Neutron star"};
        if (ImGui::Combo(
                "Spacetime mode", &spacetime_mode, spacetime_modes, 5)) {
            const auto debug_mode = spacetime_settings.debug_mode;
            spacetime_settings = spacetime::make_spacetime_demo_settings(
                static_cast<spacetime::SpacetimeDemoMode>(spacetime_mode));
            spacetime_settings.debug_mode = debug_mode;
        }
        int spacetime_debug = static_cast<int>(spacetime_settings.debug_mode);
        const char* spacetime_debug_modes[] = {"Beauty",
                                               "Escape",
                                               "Horizon",
                                               "Steps",
                                               "Disk hit",
                                               "Grid",
                                               "Integrator branch",
                                               "Orbit error",
                                               "Disk image order",
                                               "Unresolved samples",
                                               "Orbital velocity",
                                               "Neutron density",
                                               "Neutron pressure",
                                               "Neutron mass"};
        if (ImGui::Combo("Spacetime debug",
                         &spacetime_debug,
                         spacetime_debug_modes,
                         14)) {
            spacetime_settings.debug_mode =
                static_cast<spacetime::SpacetimeDebugMode>(spacetime_debug);
        }
        ImGui::SliderFloat("Mass", &spacetime_settings.mass, 0.001F, 16.0F);
        ImGui::SliderFloat("Radius", &spacetime_settings.radius, 0.05F, 16.0F);
        ImGui::SliderFloat(
            "Disk inner", &spacetime_settings.disk_inner_radius, 0.05F, 16.0F);
        ImGui::SliderFloat(
            "Disk outer", &spacetime_settings.disk_outer_radius, 0.1F, 32.0F);
        ImGui::SliderFloat(
            "Disk brightness", &spacetime_settings.disk_brightness, 0.0F, 8.0F);
        ImGui::SliderFloat(
            "Disk density", &spacetime_settings.disk_density, 0.0F, 4.0F);
        ImGui::SliderFloat("Disk scale height",
                           &spacetime_settings.disk_scale_height,
                           0.01F,
                           1.5F);
        ImGui::SliderFloat(
            "Disk extinction", &spacetime_settings.disk_extinction, 0.0F, 8.0F);
        ImGui::SliderFloat(
            "Disk turbulence", &spacetime_settings.disk_turbulence, 0.0F, 2.0F);
        ImGui::SliderFloat(
            "Disk flow speed", &spacetime_settings.disk_flow_speed, 0.0F, 4.0F);
        if (spacetime_settings.mode ==
            spacetime::SpacetimeDemoMode::blackhole) {
            ImGui::SliderFloat("Disk radial inflow",
                               &spacetime_settings.disk_radial_inflow_speed,
                               0.0F,
                               0.05F,
                               "%.4f Rs/s");
            ImGui::SliderFloat(
                "Turbulence evolution",
                &spacetime_settings.disk_turbulence_evolution_speed,
                0.0F,
                1.0F,
                "%.3f cycles/s");
        }
        int spacetime_quality =
            static_cast<int>(spacetime_settings.quality_mode);
        const char* quality_modes[] = {"Low", "Balanced", "High"};
        if (ImGui::Combo(
                "Spacetime quality", &spacetime_quality, quality_modes, 3)) {
            spacetime_settings.quality_mode =
                static_cast<spacetime::SpacetimeQualityMode>(spacetime_quality);
        }
        ImGui::SliderFloat(
            "FOV", &spacetime_settings.fov_degrees, 20.0F, 95.0F);
        ImGui::SliderFloat("Disk incline",
                           &spacetime_settings.disk_inclination,
                           -1.25F,
                           1.25F);
        ImGui::SliderFloat("Ring brightness",
                           &spacetime_settings.ring_brightness,
                           0.0F,
                           12.0F);
        ImGui::SliderFloat(
            "Stars", &spacetime_settings.starfield_brightness, 0.0F, 4.0F);
        ImGui::SliderFloat(
            "Lensing", &spacetime_settings.lensing_strength, 0.0F, 4.0F);
        if (spacetime_settings.mode == spacetime::SpacetimeDemoMode::lensing) {
            ImGui::SliderFloat("Einstein radius",
                               &spacetime_settings.lensing_einstein_radius,
                               0.0F,
                               1.0F);
            ImGui::SliderFloat("External shear",
                               &spacetime_settings.lensing_external_shear,
                               -0.45F,
                               0.45F);
            ImGui::SliderFloat("Source speed",
                               &spacetime_settings.lensing_source_speed,
                               0.0F,
                               4.0F);
        }
        ImGui::SliderFloat("Camera distance",
                           &spacetime_settings.camera_distance,
                           2.0F,
                           24.0F);
        ImGui::SliderFloat("Observer velocity",
                           &spacetime_settings.observer_velocity,
                           -0.95F,
                           0.95F);
        ImGui::SliderFloat(
            "Kerr spin", &spacetime_settings.kerr_spin, -0.99F, 0.99F);
        if (spacetime_settings.mode ==
            spacetime::SpacetimeDemoMode::neutron_star) {
            ImGui::SliderFloat("Neutron mass (solar)",
                               &spacetime_settings.neutron_mass_solar,
                               0.5F,
                               2.5F);
            ImGui::SliderFloat("Neutron radius (km)",
                               &spacetime_settings.neutron_radius_km,
                               8.0F,
                               18.0F);
            ImGui::SliderFloat("Pulsar rotation (Hz)",
                               &spacetime_settings.neutron_rotation_hz,
                               0.0F,
                               10.0F);
            ImGui::SliderFloat("Magnetic obliquity",
                               &spacetime_settings.neutron_magnetic_obliquity,
                               0.0F,
                               1.5707963F);
            ImGui::SliderFloat("Hotspot angle",
                               &spacetime_settings.neutron_hotspot_angle,
                               0.02F,
                               0.8F);
            ImGui::SliderFloat("Field brightness",
                               &spacetime_settings.neutron_field_brightness,
                               0.0F,
                               4.0F);
            ImGui::SliderFloat("Beam brightness",
                               &spacetime_settings.neutron_beam_brightness,
                               0.0F,
                               4.0F);
        }
        const bool black_hole_uses_hybrid_integration =
            spacetime_settings.mode == spacetime::SpacetimeDemoMode::blackhole;
        ImGui::BeginDisabled(black_hole_uses_hybrid_integration);
        ImGui::Checkbox("Geodesic LUT (experimental paths)",
                        &spacetime_settings.use_geodesic_lut);
        ImGui::EndDisabled();
        ImGui::Checkbox("Redshift", &spacetime_settings.redshift_enabled);
        ImGui::Checkbox("Doppler", &spacetime_settings.doppler_enabled);
        spacetime_settings =
            spacetime::clamp_spacetime_settings(spacetime_settings);
        ImGui::SeparatorText("Structured buffer");
        int element_count = static_cast<int>(buffer_settings.element_count);
        ImGui::SliderInt("Elements", &element_count, 1, 4096);
        buffer_settings.element_count =
            static_cast<std::uint32_t>(std::max(element_count, 1));
        ImGui::SliderFloat("Amplitude", &buffer_settings.amplitude, 0.0F, 8.0F);
        ImGui::SliderFloat(
            "Frequency", &buffer_settings.frequency, 0.0F, 16.0F);
        buffer_settings =
            compute::clamp_buffer_update_settings(buffer_settings);
        ImGui::Text("Buffer groups %ux%ux%u",
                    buffer_stats.groups.x,
                    buffer_stats.groups.y,
                    buffer_stats.groups.z);
        for (const auto& sample : buffer_stats.samples) {
            ImGui::Text("Sample %u: %.3f %.3f %.1f %.1f",
                        sample.index,
                        sample.element.value.x,
                        sample.element.value.y,
                        sample.element.value.z,
                        sample.element.value.w);
        }

        ImGui::SeparatorText("Simulation controls");
        ImGui::Checkbox("Paused", &simulation_controls.paused);
        if (ImGui::Button("Step")) {
            simulation_controls.step_once = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Reset")) {
            simulation_controls.reset_requested = true;
        }
        int seed = static_cast<int>(simulation_controls.seed);
        ImGui::InputInt("Seed", &seed);
        simulation_controls.seed =
            static_cast<std::uint32_t>(std::max(seed, 1));
        ImGui::SliderFloat("Fixed dt",
                           &simulation_controls.fixed_dt,
                           1.0F / 240.0F,
                           1.0F / 15.0F);
        simulation_controls =
            compute::clamp_simulation_controls(simulation_controls);
        ImGui::Text("Counters active %u overflow %u invalid %u groups %u",
                    simulation_counters.active_count,
                    simulation_counters.overflow_count,
                    simulation_counters.invalid_value_count,
                    simulation_counters.dispatch_group_count);

        ImGui::SeparatorText("GPU particles");
        int particle_count = static_cast<int>(particle_settings.particle_count);
        ImGui::SliderInt("Particle count", &particle_count, 1, 65536);
        particle_settings.particle_count =
            static_cast<std::uint32_t>(std::max(particle_count, 1));
        ImGui::SliderFloat(
            "Lifetime", &particle_settings.lifetime_seconds, 0.25F, 16.0F);
        ImGui::SliderFloat(
            "Spawn radius", &particle_settings.spawn_radius, 0.0F, 8.0F);
        ImGui::SliderFloat(
            "Initial speed", &particle_settings.initial_speed, 0.0F, 8.0F);
        particle_settings.seed = simulation_controls.seed;
        particle_settings =
            compute::clamp_particle_sim_settings(particle_settings);
        ImGui::Text("Billboards %u, vertices %u",
                    particle_stats.particle_count,
                    particle_stats.billboard_vertex_count);
        ImGui::Text("Particle groups %ux%ux%u",
                    particle_stats.update_groups.x,
                    particle_stats.update_groups.y,
                    particle_stats.update_groups.z);

        ImGui::SeparatorText("Spatial hash");
        spatial_hash_settings.max_items = particle_settings.particle_count;
        ImGui::SliderFloat(
            "Cell size", &spatial_hash_settings.cell_size, 0.05F, 4.0F);
        int max_items_per_cell =
            static_cast<int>(spatial_hash_settings.max_items_per_cell);
        ImGui::SliderInt("Items/cell", &max_items_per_cell, 1, 256);
        spatial_hash_settings.max_items_per_cell =
            static_cast<std::uint32_t>(std::max(max_items_per_cell, 1));
        spatial_hash_settings =
            compute::clamp_spatial_hash_settings(spatial_hash_settings);
        ImGui::Text("Grid %ux%ux%u, cells %u",
                    spatial_hash_stats.grid.dimensions.x,
                    spatial_hash_stats.grid.dimensions.y,
                    spatial_hash_stats.grid.dimensions.z,
                    spatial_hash_stats.grid.cell_count);
        ImGui::Text("Occupancy %.2f items/cell, %.1f%% capacity",
                    spatial_hash_stats.average_items_per_cell,
                    spatial_hash_stats.capacity_use * 100.0F);

        ImGui::SeparatorText("Boids");
        ImGui::Checkbox("Boid billboards", &boid_render_settings.enabled);
        int boid_count = static_cast<int>(boid_settings.boid_count);
        ImGui::SliderInt("Boid count", &boid_count, 1, 32768);
        boid_settings.boid_count =
            static_cast<std::uint32_t>(std::max(boid_count, 1));
        ImGui::SliderFloat(
            "Neighbor radius", &boid_settings.neighbor_radius, 0.05F, 8.0F);
        ImGui::SliderFloat("Separation radius",
                           &boid_settings.separation_radius,
                           0.01F,
                           boid_settings.neighbor_radius);
        ImGui::SliderFloat(
            "Boid max speed", &boid_settings.max_speed, 0.01F, 16.0F);
        ImGui::SliderFloat(
            "Boid size", &boid_render_settings.size_scale, 0.001F, 0.1F);
        ImGui::SliderFloat(
            "Boid world scale", &boid_render_settings.world_scale, 0.5F, 32.0F);
        boid_settings = compute::clamp_boid_settings(boid_settings);
        boid_render_settings =
            compute::clamp_boid_render_settings(boid_render_settings);
        ImGui::Text("Boid vertices %u%s",
                    boid_render_stats.billboard_vertex_count,
                    boid_render_stats.render_enabled ? "" : " disabled");

        ImGui::SeparatorText("Cloth");
        ImGui::Checkbox("Cloth points", &cloth_render_settings.enabled);
        ImGui::Checkbox("Cloth wire", &cloth_render_settings.wireframe);
        int cloth_columns = static_cast<int>(cloth_settings.columns);
        int cloth_rows = static_cast<int>(cloth_settings.rows);
        ImGui::SliderInt("Cloth columns", &cloth_columns, 2, 128);
        ImGui::SliderInt("Cloth rows", &cloth_rows, 2, 128);
        cloth_settings.columns =
            static_cast<std::uint32_t>(std::max(cloth_columns, 2));
        cloth_settings.rows =
            static_cast<std::uint32_t>(std::max(cloth_rows, 2));
        ImGui::SliderFloat(
            "Cloth spacing", &cloth_settings.spacing, 0.01F, 0.5F);
        ImGui::SliderFloat(
            "Cloth damping", &cloth_solve_settings.damping, 0.8F, 1.0F);
        int cloth_iterations =
            static_cast<int>(cloth_solve_settings.iterations);
        ImGui::SliderInt("Cloth iterations", &cloth_iterations, 1, 16);
        cloth_solve_settings.iterations =
            static_cast<std::uint32_t>(std::max(cloth_iterations, 1));
        ImGui::SliderFloat(
            "Cloth scale", &cloth_render_settings.world_scale, 0.5F, 16.0F);
        cloth_settings = compute::clamp_cloth_settings(cloth_settings);
        cloth_solve_settings =
            compute::clamp_cloth_solve_settings(cloth_solve_settings);
        cloth_render_settings =
            compute::clamp_cloth_render_settings(cloth_render_settings);
        ImGui::Text("Cloth points %u, line indices %u%s",
                    cloth_render_stats.point_vertex_count,
                    cloth_render_stats.structural_line_index_count,
                    cloth_render_stats.render_enabled ? "" : " disabled");

        ImGui::SeparatorText("Terrain");
        ImGui::Checkbox("Terrain grid", &terrain_render_settings.enabled);
        ImGui::Checkbox("Terrain wire", &terrain_render_settings.wireframe);
        int terrain_size = static_cast<int>(terrain_settings.width);
        ImGui::SliderInt("Terrain size", &terrain_size, 16, 2048);
        terrain_settings.width =
            static_cast<std::uint32_t>(std::max(terrain_size, 16));
        terrain_settings.height = terrain_settings.width;
        ImGui::SliderFloat(
            "Terrain height", &terrain_settings.height_scale, 0.0F, 16.0F);
        ImGui::SliderFloat(
            "Terrain noise", &terrain_settings.noise_scale, 0.1F, 16.0F);
        int terrain_grid =
            static_cast<int>(terrain_render_settings.grid_resolution);
        ImGui::SliderInt("Terrain grid res", &terrain_grid, 2, 256);
        terrain_render_settings.grid_resolution =
            static_cast<std::uint32_t>(std::max(terrain_grid, 2));
        terrain_settings = compute::clamp_terrain_settings(terrain_settings);
        terrain_render_settings =
            compute::clamp_terrain_render_settings(terrain_render_settings);
        ImGui::Text("Terrain vertices %u, quads %u%s",
                    terrain_render_stats.vertex_count,
                    terrain_render_stats.quad_count,
                    terrain_render_stats.render_enabled ? "" : " disabled");

        ImGui::SeparatorText("Field");
        int field_size = static_cast<int>(field_settings.width);
        ImGui::SliderInt("Field size", &field_size, 8, 2048);
        field_settings.width =
            static_cast<std::uint32_t>(std::max(field_size, 8));
        field_settings.height = field_settings.width;
        ImGui::SliderFloat(
            "Field damping", &field_settings.damping, 0.0F, 1.0F);
        ImGui::SliderFloat("Field dt",
                           &field_simulation_settings.time_step,
                           1.0F / 240.0F,
                           1.0F / 15.0F);
        ImGui::SliderFloat(
            "Field wave", &field_simulation_settings.wave_speed, 0.0F, 4.0F);
        ImGui::SliderFloat("Field diffusion",
                           &field_simulation_settings.diffusion,
                           0.0F,
                           1.0F);
        ImGui::Checkbox("Field paused", &simulation_controls.paused);
        if (ImGui::Button("Field step")) {
            simulation_controls.step_once = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Field reset")) {
            simulation_controls.reset_requested = true;
        }
        ImGui::Checkbox("Field brush", &field_brush_settings.enabled);
        ImGui::SliderFloat2(
            "Brush center", &field_brush_settings.center_uv.x, 0.0F, 1.0F);
        ImGui::SliderFloat(
            "Brush radius", &field_brush_settings.radius, 0.001F, 0.5F);
        ImGui::SliderFloat(
            "Brush strength", &field_brush_settings.strength, -8.0F, 8.0F);
        field_settings = compute::clamp_field_settings(field_settings);
        field_simulation_settings =
            compute::clamp_field_simulation_settings(field_simulation_settings);
        field_brush_settings =
            compute::clamp_field_brush_settings(field_brush_settings);
        ImGui::Text("Field cells %u, groups %ux%u, brush cells %u%s",
                    field_display_stats.cell_count,
                    field_display_stats.groups.x,
                    field_display_stats.groups.y,
                    field_brush_stats.affected_cell_count,
                    field_brush_stats.enabled ? "" : " disabled");
    }

    if (ImGui::CollapsingHeader("Shadows", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("Enabled", &shadow_settings.enabled);
        ImGui::SliderFloat(
            "Depth bias", &shadow_settings.depth_bias, 0.0F, 0.02F, "%.5f");
        ImGui::Checkbox("Debug map", &show_shadow_debug_);
        if (show_shadow_debug_ && shadow_debug_descriptor_ != VK_NULL_HANDLE) {
            const auto texture_id = static_cast<ImTextureID>(
                reinterpret_cast<std::uintptr_t>(shadow_debug_descriptor_));
            ImGui::Image(texture_id, ImVec2{192.0F, 192.0F});
        }
    }

    if (ImGui::CollapsingHeader("Advanced Raster")) {
        ImGui::Checkbox("Experimental paths",
                        &advanced_raster_settings.allow_experimental_features);

        ImGui::SeparatorText("Depth");
        ImGui::Checkbox("Depth prepass",
                        &advanced_raster_settings.depth_prepass.enabled);
        ImGui::BeginDisabled(!advanced_raster_settings.depth_prepass.enabled);
        ImGui::Checkbox("Reuse prepass depth",
                        &advanced_raster_settings.depth_prepass.reuse_depth);
        ImGui::Checkbox("Depth debug",
                        &advanced_raster_settings.depth_prepass.debug_depth);
        ImGui::EndDisabled();

        ImGui::SeparatorText("Lighting");
        const char* lighting_paths[] = {
            "Forward", "Deferred", "Forward+", "Clustered"};
        int lighting_path =
            static_cast<int>(advanced_raster_settings.lighting_path);
        ImGui::BeginDisabled(
            !advanced_raster_settings.allow_experimental_features);
        if (ImGui::Combo("Path",
                         &lighting_path,
                         lighting_paths,
                         raster_lighting_path_count)) {
            advanced_raster_settings.lighting_path =
                static_cast<RasterLightingPath>(lighting_path);
        }

        ImGui::SeparatorText("Occlusion");
        ImGui::Checkbox("SSAO", &advanced_raster_settings.ssao.enabled);
        ImGui::SliderFloat("SSAO radius",
                           &advanced_raster_settings.ssao.radius,
                           min_ssao_radius,
                           max_ssao_radius);
        ImGui::SliderFloat("SSAO bias",
                           &advanced_raster_settings.ssao.bias,
                           min_ssao_bias,
                           max_ssao_bias,
                           "%.4f");
        ImGui::SliderFloat("SSAO intensity",
                           &advanced_raster_settings.ssao.intensity,
                           min_ssao_intensity,
                           max_ssao_intensity);

        ImGui::SeparatorText("Advanced");
        ImGui::Checkbox("Cascaded shadows",
                        &advanced_raster_settings.cascaded_shadow_maps.enabled);
        int cascade_count = static_cast<int>(
            advanced_raster_settings.cascaded_shadow_maps.cascade_count);
        ImGui::SliderInt("Cascade count", &cascade_count, 1, 4);
        advanced_raster_settings.cascaded_shadow_maps.cascade_count =
            static_cast<std::uint32_t>(cascade_count);
        ImGui::SliderFloat(
            "Cascade split",
            &advanced_raster_settings.cascaded_shadow_maps.split_lambda,
            0.0F,
            1.0F);
        ImGui::Checkbox(
            "SSR", &advanced_raster_settings.screen_space_reflections.enabled);
        int ssr_steps = static_cast<int>(
            advanced_raster_settings.screen_space_reflections.max_steps);
        ImGui::SliderInt("SSR steps", &ssr_steps, 1, 256);
        advanced_raster_settings.screen_space_reflections.max_steps =
            static_cast<std::uint32_t>(ssr_steps);
        ImGui::SliderFloat(
            "SSR thickness",
            &advanced_raster_settings.screen_space_reflections.thickness,
            0.001F,
            1.0F,
            "%.3f");

        ImGui::SeparatorText("Fog");
        ImGui::Checkbox("Volumetric fog",
                        &advanced_raster_settings.volumetric_fog.enabled);
        ImGui::SliderFloat("Fog density",
                           &advanced_raster_settings.volumetric_fog.density,
                           min_volumetric_fog_density,
                           max_volumetric_fog_density,
                           "%.3f");
        ImGui::SliderFloat(
            "Fog height falloff",
            &advanced_raster_settings.volumetric_fog.height_falloff,
            min_volumetric_fog_height_falloff,
            max_volumetric_fog_height_falloff);
        int fog_steps = static_cast<int>(
            advanced_raster_settings.volumetric_fog.step_count);
        ImGui::SliderInt("Fog steps",
                         &fog_steps,
                         static_cast<int>(min_volumetric_fog_steps),
                         static_cast<int>(max_volumetric_fog_steps));
        advanced_raster_settings.volumetric_fog.step_count =
            static_cast<std::uint32_t>(fog_steps);

        ImGui::SeparatorText("Motion");
        ImGui::Checkbox(
            "Particles",
            &advanced_raster_settings.cpu_billboard_particles.enabled);
        int max_particles = static_cast<int>(
            advanced_raster_settings.cpu_billboard_particles.max_particles);
        ImGui::SliderInt("Max particles",
                         &max_particles,
                         0,
                         static_cast<int>(max_cpu_billboard_particles));
        advanced_raster_settings.cpu_billboard_particles.max_particles =
            static_cast<std::uint32_t>(max_particles);
        ImGui::Checkbox("TAA", &advanced_raster_settings.temporal_aa.enabled);
        ImGui::SliderFloat("TAA feedback",
                           &advanced_raster_settings.temporal_aa.feedback,
                           min_taa_feedback,
                           max_taa_feedback,
                           "%.3f");

        ImGui::SeparatorText("Transparency");
        ImGui::Checkbox(
            "Transparent materials",
            &advanced_raster_settings.transparent_materials.enabled);
        ImGui::SliderFloat(
            "Alpha cutoff",
            &advanced_raster_settings.transparent_materials.alpha_cutoff,
            min_alpha_cutoff,
            max_alpha_cutoff);
        ImGui::Checkbox(
            "Sorted blending",
            &advanced_raster_settings.transparent_materials.sorted_blending);
        ImGui::EndDisabled();

        const char* debug_views[] = {"None",
                                     "Depth",
                                     "G-buffer normal",
                                     "G-buffer base color",
                                     "G-buffer material",
                                     "G-buffer emissive",
                                     "SSAO raw",
                                     "SSAO blurred",
                                     "Tile light counts",
                                     "Cluster occupancy",
                                     "Cascades",
                                     "SSR hit mask",
                                     "Fog",
                                     "Particles",
                                     "Velocity"};
        int debug_view = static_cast<int>(advanced_raster_settings.debug_view);
        if (ImGui::Combo("Debug view",
                         &debug_view,
                         debug_views,
                         advanced_raster_debug_view_count)) {
            advanced_raster_settings.debug_view =
                static_cast<AdvancedRasterDebugView>(debug_view);
        }
        advanced_raster_settings =
            clamp_advanced_raster_settings(advanced_raster_settings);
    }

    if (ImGui::CollapsingHeader("Assets")) {
        if (ImGui::BeginTable("asset_snapshot", 4)) {
            ImGui::TableSetupColumn("Type");
            ImGui::TableSetupColumn("Name");
            ImGui::TableSetupColumn("Gen");
            ImGui::TableSetupColumn("Path");
            ImGui::TableHeadersRow();
            for (const auto& record : asset_snapshot.records) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(
                    std::string{assets::asset_kind_name(record.kind)}.c_str());
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(record.name.c_str());
                ImGui::TableNextColumn();
                ImGui::Text(
                    "%u%s", record.generation, record.alive ? "" : " stale");
                ImGui::TableNextColumn();
                const auto path = record.source_path.generic_string();
                ImGui::TextUnformatted(path.empty() ? "-" : path.c_str());
            }
            ImGui::EndTable();
        }
    }
    ImGui::End();
}

void ImGuiLayer::build_light_gizmos(
    const CameraGpuData& camera_data,
    VkExtent2D extent,
    std::span<const DirectionalLight> directional_lights,
    std::span<const PointLight> point_lights)
{
    if (!initialized_) {
        return;
    }

    auto* draw_list = ImGui::GetForegroundDrawList();
    for (std::size_t index = 0; index < point_lights.size(); ++index) {
        const auto& light = point_lights[index];
        const auto projected = project_world_to_screen(
            light.position, camera_data.view_projection, extent);
        if (!projected.visible) {
            continue;
        }

        const ImVec2 center{projected.screen.x, projected.screen.y};
        draw_list->AddCircleFilled(
            center, 7.0F, light_color(light.color, 0.85F), 16);
        draw_list->AddCircle(
            center, 11.0F, IM_COL32(255, 255, 255, 210), 16, 2.0F);
        draw_list->AddText(ImVec2{center.x + 13.0F, center.y - 8.0F},
                           IM_COL32(255, 255, 255, 230),
                           ("P" + std::to_string(index + 1U)).c_str());
    }

    for (std::size_t index = 0; index < directional_lights.size(); ++index) {
        const auto& light = directional_lights[index];
        const auto direction = glm::length(light.direction) > 0.0001F
                                   ? glm::normalize(light.direction)
                                   : glm::vec3{0.0F, -1.0F, 0.0F};
        const auto anchor = directional_gizmo_anchor(direction);
        const auto tip = anchor + direction * 0.8F;
        const auto start = project_world_to_screen(
            anchor, camera_data.view_projection, extent);
        const auto end =
            project_world_to_screen(tip, camera_data.view_projection, extent);
        if (!start.visible || !end.visible) {
            continue;
        }

        const ImVec2 start_screen{start.screen.x, start.screen.y};
        const ImVec2 end_screen{end.screen.x, end.screen.y};
        const auto color = light_color(light.color, 0.95F);
        draw_list->AddLine(start_screen, end_screen, color, 3.0F);
        draw_list->AddCircleFilled(end_screen, 5.0F, color, 12);
        draw_list->AddText(
            ImVec2{start_screen.x + 8.0F, start_screen.y - 10.0F},
            IM_COL32(255, 255, 255, 230),
            ("D" + std::to_string(index + 1U)).c_str());
    }
}

void ImGuiLayer::render(VkCommandBuffer command_buffer,
                        std::uint32_t image_index)
{
    if (!initialized_) {
        return;
    }
    ImGui::Render();
    const vk::ScopedCommandLabel label{
        command_buffer, "Dear ImGui Overlay", 0.9F, 0.7F, 0.2F};
    const VkRenderPassBeginInfo begin_info{
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
        .pNext = nullptr,
        .renderPass = render_pass_,
        .framebuffer = framebuffers_.at(image_index),
        .renderArea =
            VkRect2D{
                .offset = VkOffset2D{.x = 0, .y = 0},
                .extent = extent_,
            },
        .clearValueCount = 0,
        .pClearValues = nullptr,
    };
    vkCmdBeginRenderPass(
        command_buffer, &begin_info, VK_SUBPASS_CONTENTS_INLINE);
    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), command_buffer);
    vkCmdEndRenderPass(command_buffer);
}

void ImGuiLayer::release_swapchain_resources() noexcept
{
    destroy_framebuffers();
}

void ImGuiLayer::recreate_framebuffers(VkExtent2D extent,
                                       std::span<const VkImageView> image_views)
{
    destroy_framebuffers();
    create_framebuffers(extent, image_views);
}

void ImGuiLayer::on_swapchain_recreated(
    std::uint32_t min_image_count,
    VkFormat color_format,
    VkExtent2D extent,
    std::span<const VkImageView> image_views)
{
    if (initialized_) {
        ImGui_ImplVulkan_SetMinImageCount(min_image_count);
    }

    if (color_format != color_format_) {
        destroy_framebuffers();
        destroy_render_pass();
        create_render_pass(color_format);
        if (initialized_) {
            const auto pipeline_info = imgui_pipeline_info(render_pass_);
            ImGui_ImplVulkan_CreateMainPipeline(&pipeline_info);
        }
    }

    recreate_framebuffers(extent, image_views);
}

bool ImGuiLayer::wants_keyboard() const noexcept
{
    return initialized_ && ImGui::GetIO().WantCaptureKeyboard;
}

bool ImGuiLayer::wants_mouse() const noexcept
{
    return initialized_ && ImGui::GetIO().WantCaptureMouse;
}

void ImGuiLayer::destroy() noexcept
{
    if (initialized_) {
        if (bloom_debug_descriptor_ != VK_NULL_HANDLE) {
            ImGui_ImplVulkan_RemoveTexture(bloom_debug_descriptor_);
            bloom_debug_descriptor_ = VK_NULL_HANDLE;
        }
        if (shadow_debug_descriptor_ != VK_NULL_HANDLE) {
            ImGui_ImplVulkan_RemoveTexture(shadow_debug_descriptor_);
            shadow_debug_descriptor_ = VK_NULL_HANDLE;
        }
        ImGui_ImplVulkan_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        initialized_ = false;
    }
    destroy_framebuffers();
    destroy_render_pass();
    if (descriptor_pool_ != VK_NULL_HANDLE) {
        vkDestroyDescriptorPool(device_, descriptor_pool_, nullptr);
        descriptor_pool_ = VK_NULL_HANDLE;
    }
}

void ImGuiLayer::destroy_framebuffers() noexcept
{
    for (const auto framebuffer : framebuffers_) {
        vkDestroyFramebuffer(device_, framebuffer, nullptr);
    }
    framebuffers_.clear();
}

void ImGuiLayer::destroy_render_pass() noexcept
{
    if (render_pass_ != VK_NULL_HANDLE) {
        vkDestroyRenderPass(device_, render_pass_, nullptr);
        render_pass_ = VK_NULL_HANDLE;
    }
    color_format_ = VK_FORMAT_UNDEFINED;
}

void ImGuiLayer::create_render_pass(VkFormat color_format)
{
    const VkAttachmentDescription color_attachment{
        .flags = 0,
        .format = color_format,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .loadOp = VK_ATTACHMENT_LOAD_OP_LOAD,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
        .initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
    };
    const VkAttachmentReference color_reference{
        .attachment = 0,
        .layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
    };
    const VkSubpassDescription subpass{
        .flags = 0,
        .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
        .inputAttachmentCount = 0,
        .pInputAttachments = nullptr,
        .colorAttachmentCount = 1,
        .pColorAttachments = &color_reference,
        .pResolveAttachments = nullptr,
        .pDepthStencilAttachment = nullptr,
        .preserveAttachmentCount = 0,
        .pPreserveAttachments = nullptr,
    };
    const VkSubpassDependency dependency{
        .srcSubpass = VK_SUBPASS_EXTERNAL,
        .dstSubpass = 0,
        .srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
        .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT |
                         VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
        .dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT,
    };
    const VkRenderPassCreateInfo create_info{
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .attachmentCount = 1,
        .pAttachments = &color_attachment,
        .subpassCount = 1,
        .pSubpasses = &subpass,
        .dependencyCount = 1,
        .pDependencies = &dependency,
    };

    check_vk(vkCreateRenderPass(device_, &create_info, nullptr, &render_pass_),
             "Failed to create Dear ImGui render pass.");
    color_format_ = color_format;
    vk::set_object_name(device_,
                        VK_OBJECT_TYPE_RENDER_PASS,
                        vk::object_handle(render_pass_),
                        "Dear ImGui Render Pass");
}

void ImGuiLayer::create_framebuffers(VkExtent2D extent,
                                     std::span<const VkImageView> image_views)
{
    if (render_pass_ == VK_NULL_HANDLE || image_views.empty()) {
        throw std::runtime_error(
            "Cannot create Dear ImGui framebuffers without a render pass and "
            "swapchain image views.");
    }

    extent_ = extent;
    framebuffers_.resize(image_views.size(), VK_NULL_HANDLE);
    for (std::size_t index = 0; index < image_views.size(); ++index) {
        const VkImageView attachments[] = {image_views[index]};
        const VkFramebufferCreateInfo create_info{
            .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .renderPass = render_pass_,
            .attachmentCount = 1,
            .pAttachments = attachments,
            .width = extent.width,
            .height = extent.height,
            .layers = 1,
        };
        check_vk(vkCreateFramebuffer(
                     device_, &create_info, nullptr, &framebuffers_[index]),
                 "Failed to create Dear ImGui framebuffer.");
        vk::set_object_name(device_,
                            VK_OBJECT_TYPE_FRAMEBUFFER,
                            vk::object_handle(framebuffers_[index]),
                            "Dear ImGui Framebuffer " + std::to_string(index));
    }
}

} // namespace lg::render
