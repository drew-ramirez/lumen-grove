#pragma once

#include "compute/Boids.hpp"
#include "compute/BufferUpdate.hpp"
#include "compute/Cloth.hpp"
#include "compute/ComputeImage.hpp"
#include "compute/Field.hpp"
#include "compute/ParticleSim.hpp"
#include "compute/QueuePolicy.hpp"
#include "compute/SimulationControls.hpp"
#include "compute/SpatialHash.hpp"
#include "compute/Terrain.hpp"
#include "raytracing/PathTracer.hpp"
#include "render/Camera.hpp"
#include "render/Lighting.hpp"
#include "render/Materials.hpp"
#include "render/RenderFeatures.hpp"
#include "render/RenderTargets.hpp"
#include "render/RendererStats.hpp"
#include "render/ShadowConfig.hpp"
#include "spacetime/Spacetime.hpp"

#include <volk.h>

#include <array>
#include <cstdint>
#include <span>
#include <vector>

struct GLFWwindow;

namespace lg::assets {
struct AssetDebugSnapshot;
} // namespace lg::assets

namespace lg::render {

struct ImGuiLayerCreateInfo {
    GLFWwindow* window{nullptr};
    VkInstance instance{VK_NULL_HANDLE};
    VkPhysicalDevice physical_device{VK_NULL_HANDLE};
    VkDevice device{VK_NULL_HANDLE};
    std::uint32_t queue_family{0};
    VkQueue queue{VK_NULL_HANDLE};
    VkFormat color_format{VK_FORMAT_UNDEFINED};
    VkExtent2D extent{};
    std::span<const VkImageView> image_views{};
    std::uint32_t min_image_count{2};
    std::uint32_t image_count{2};
};

class ImGuiLayer {
  public:
    ImGuiLayer() = default;
    explicit ImGuiLayer(const ImGuiLayerCreateInfo& create_info);
    ~ImGuiLayer();

    ImGuiLayer(const ImGuiLayer&) = delete;
    ImGuiLayer& operator=(const ImGuiLayer&) = delete;
    ImGuiLayer(ImGuiLayer&&) = delete;
    ImGuiLayer& operator=(ImGuiLayer&&) = delete;

    void begin_frame();
    void set_shadow_debug_image(VkSampler sampler,
                                VkImageView image_view,
                                VkImageLayout image_layout);
    void set_bloom_debug_image(VkSampler sampler,
                               VkImageView image_view,
                               VkImageLayout image_layout);
    void set_compute_debug_image(VkSampler sampler,
                                 VkImageView image_view,
                                 VkImageLayout image_layout);
    void set_path_trace_debug_images(VkSampler sampler,
                                     VkImageView raw_view,
                                     VkImageView denoised_view,
                                     VkImageLayout image_layout);
    void build_debug_panel(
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
        const assets::AssetDebugSnapshot& asset_snapshot);
    void
    build_light_gizmos(const CameraGpuData& camera_data,
                       VkExtent2D extent,
                       std::span<const DirectionalLight> directional_lights,
                       std::span<const PointLight> point_lights);
    void render(VkCommandBuffer command_buffer, std::uint32_t image_index);
    void release_swapchain_resources() noexcept;
    void recreate_framebuffers(VkExtent2D extent,
                               std::span<const VkImageView> image_views);
    void on_swapchain_recreated(std::uint32_t min_image_count,
                                VkFormat color_format,
                                VkExtent2D extent,
                                std::span<const VkImageView> image_views);

    [[nodiscard]] bool wants_keyboard() const noexcept;
    [[nodiscard]] bool wants_mouse() const noexcept;
    [[nodiscard]] bool use_debug_clear_color() const noexcept
    {
        return use_debug_clear_color_;
    }
    [[nodiscard]] std::array<float, 4> debug_clear_color() const noexcept
    {
        return debug_clear_color_;
    }

  private:
    void destroy() noexcept;
    void destroy_framebuffers() noexcept;
    void destroy_render_pass() noexcept;
    void create_render_pass(VkFormat color_format);
    void create_framebuffers(VkExtent2D extent,
                             std::span<const VkImageView> image_views);

    VkDevice device_{VK_NULL_HANDLE};
    VkRenderPass render_pass_{VK_NULL_HANDLE};
    VkDescriptorPool descriptor_pool_{VK_NULL_HANDLE};
    VkDescriptorSet shadow_debug_descriptor_{VK_NULL_HANDLE};
    VkDescriptorSet bloom_debug_descriptor_{VK_NULL_HANDLE};
    VkDescriptorSet compute_debug_descriptor_{VK_NULL_HANDLE};
    VkDescriptorSet path_trace_raw_descriptor_{VK_NULL_HANDLE};
    VkDescriptorSet path_trace_denoised_descriptor_{VK_NULL_HANDLE};
    std::vector<VkFramebuffer> framebuffers_{};
    VkExtent2D extent_{};
    VkFormat color_format_{VK_FORMAT_UNDEFINED};
    bool initialized_{false};
    bool show_stats_{true};
    bool show_shadow_debug_{false};
    bool show_bloom_debug_{false};
    bool show_compute_debug_{true};
    bool show_path_trace_debug_{true};
    bool use_debug_clear_color_{false};
    std::array<float, 4> debug_clear_color_{0.03F, 0.08F, 0.12F, 1.0F};
};

} // namespace lg::render
