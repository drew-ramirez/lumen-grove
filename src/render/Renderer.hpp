#pragma once

#include "assets/AssetManager.hpp"
#include "passes/BloomPass.hpp"
#include "passes/ClearPass.hpp"
#include "passes/ComputeImagePass.hpp"
#include "passes/MeshPass.hpp"
#include "passes/ParticlePass.hpp"
#include "passes/PathTracePass.hpp"
#include "passes/ShadowPass.hpp"
#include "passes/SkyboxPass.hpp"
#include "passes/SpacetimePass.hpp"
#include "passes/ToneMapPass.hpp"
#include "passes/TrianglePass.hpp"
#include "platform/Window.hpp"
#include "render/Camera.hpp"
#include "render/ImGuiLayer.hpp"
#include "render/RenderFeatures.hpp"
#include "render/RenderTargets.hpp"
#include "render/RendererStats.hpp"
#include "scene/Scene.hpp"
#include "spacetime/NBody.hpp"
#include "spacetime/Spacetime.hpp"
#include "spacetime/TovSolver.hpp"
#include "vk/Device.hpp"
#include "vk/FrameContext.hpp"
#include "vk/Image.hpp"
#include "vk/Memory.hpp"
#include "vk/PipelineCache.hpp"
#include "vk/Swapchain.hpp"
#include "vk/VulkanContext.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <vector>

#include <glm/vec4.hpp>

namespace lg {

struct RendererConfig {
    bool enable_validation{true};
    std::uint32_t shadow_resolution{render::default_shadow_resolution};
    std::optional<std::filesystem::path> gltf_scene_path{};
    bool enable_particle_overlay{true};
    spacetime::SpacetimeDemoMode spacetime_mode{
        spacetime::SpacetimeDemoMode::none};
};

class Renderer {
  public:
    Renderer(Window& window, RendererConfig config);
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;
    Renderer(Renderer&&) = delete;
    Renderer& operator=(Renderer&&) = delete;

    [[nodiscard]] bool draw_frame(double delta_seconds, double elapsed_seconds);
    void wait_idle() const;

  private:
    static constexpr std::size_t frames_in_flight = 2;

    void create_frame_contexts();
    void create_swapchain_sync();
    void create_depth_resources();
    void create_hdr_resources();
    void update_post_process_descriptors();
    void destroy_frame_contexts() noexcept;
    void destroy_swapchain_sync() noexcept;
    void recreate_swapchain();
    void update_stats(double delta_seconds);
    void frame_camera_to_scene(glm::vec4 bounds_sphere);
    [[nodiscard]] scene::Scene& active_scene();
    [[nodiscard]] const scene::Scene& active_scene() const;
    [[nodiscard]] bool should_render_particle_overlay() const noexcept;
    [[nodiscard]] spacetime::SpacetimeLensProjection
    spacetime_lens_projection(const CameraGpuData& camera_data) const;
    [[nodiscard]] CameraGpuData update_camera_buffer(vk::FrameContext& frame,
                                                     double delta_seconds);
    void update_lighting_buffer(vk::FrameContext& frame);
    [[nodiscard]] render::ShadowGpuData
    update_shadow_buffer(vk::FrameContext& frame);
    void record_command_buffer(VkCommandBuffer command_buffer,
                               std::uint32_t image_index,
                               const vk::FrameContext& frame,
                               const render::ShadowGpuData& shadow_data,
                               const CameraGpuData& camera_data,
                               const compute::SimulationStep& simulation_step,
                               double elapsed_seconds);

    Window& window_;
    vk::VulkanContext context_;
    vk::Device device_;
    vk::Allocator allocator_;
    vk::Swapchain swapchain_;
    assets::AssetManager asset_manager_;
    vk::PipelineCache pipeline_cache_{};
    assets::MaterialViewerAssets material_viewer_assets_{};
    assets::GltfSceneAssets gltf_scene_assets_{};
    render::SceneHandle scene_handle_{};
    render::SceneHandle spacetime_scene_handle_{};
    VkFormat depth_format_{VK_FORMAT_UNDEFINED};
    vk::Image depth_image_{};
    vk::Image hdr_color_image_{};
    vk::Image spacetime_scene_color_image_{};
    passes::ClearPass clear_pass_{};
    passes::TrianglePass triangle_pass_;
    passes::MeshPass mesh_pass_;
    passes::ShadowPass shadow_pass_;
    passes::SkyboxPass skybox_pass_;
    passes::ToneMapPass tone_map_pass_;
    passes::BloomPass bloom_pass_;
    passes::ComputeImagePass compute_image_pass_;
    passes::PathTracePass path_trace_pass_;
    passes::SpacetimePass spacetime_pass_;
    passes::ParticlePass particle_pass_;
    bool particle_overlay_enabled_{true};
    std::unique_ptr<render::ImGuiLayer> imgui_layer_;
    std::array<vk::FrameContext, frames_in_flight> frames_{};
    std::vector<VkSemaphore> image_render_finished_{};
    Camera camera_{};
    CameraController camera_controller_{};
    render::RendererStats stats_{};
    render::ShadowSettings shadow_settings_{};
    render::ToneMapSettings tone_map_settings_{};
    render::BloomSettings bloom_settings_{};
    compute::ComputeImageSettings compute_image_settings_{};
    rt::PathTraceSettings path_trace_settings_{};
    spacetime::SpacetimeSettings spacetime_settings_{};
    spacetime::SpacetimeBlackHolePreset spacetime_black_hole_preset_{};
    spacetime::NBodySettings nbody_settings_{
        .time_step = 1.0 / 480.0,
        .softening = 0.0001,
        .max_trail_points = 4608U,
    };
    spacetime::NBodyState nbody_state_{
        spacetime::make_nbody_preset("figure-eight")};
    double nbody_accumulator_{0.0};
    spacetime::TovProfile neutron_profile_{
        spacetime::solve_tov_profile(spacetime::TovSettings{})};
    compute::ComputeQueuePolicy compute_queue_policy_{};
    compute::ComputeQueueStats compute_queue_stats_{};
    compute::AsyncComputeSettings async_compute_settings_{};
    compute::AsyncComputeDecision async_compute_decision_{};
    compute::BufferUpdateSettings buffer_update_settings_{};
    compute::BufferUpdateStats buffer_update_stats_{};
    compute::SimulationControls simulation_controls_{};
    compute::SimulationDebugCounters simulation_counters_{};
    compute::ParticleSimSettings particle_settings_{};
    compute::SpatialHashSettings spatial_hash_settings_{};
    compute::SpatialHashDebugStats spatial_hash_stats_{};
    compute::BoidSettings boid_settings_{};
    compute::BoidRenderSettings boid_render_settings_{};
    compute::BoidRenderStats boid_render_stats_{};
    compute::ClothSettings cloth_settings_{};
    compute::ClothSolveSettings cloth_solve_settings_{};
    compute::ClothRenderSettings cloth_render_settings_{};
    compute::ClothRenderStats cloth_render_stats_{};
    compute::TerrainSettings terrain_settings_{};
    compute::TerrainRenderSettings terrain_render_settings_{};
    compute::TerrainRenderStats terrain_render_stats_{};
    compute::FieldSettings field_settings_{};
    compute::FieldSimulationSettings field_simulation_settings_{};
    compute::FieldBrushSettings field_brush_settings_{};
    compute::FieldDisplayStats field_display_stats_{};
    compute::FieldBrushStats field_brush_stats_{};
    render::EnvironmentSettings environment_settings_{};
    render::AdvancedRasterSettings advanced_raster_settings_{};
    std::size_t current_frame_{0};
};

} // namespace lg
