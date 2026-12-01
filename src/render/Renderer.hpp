#pragma once

#include "assets/AssetManager.hpp"
#include "audio/AudioWorld.hpp"
#include "gameplay/RoomGameplay.hpp"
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
#include "physics/PhysicsWorld.hpp"
#include "platform/Window.hpp"
#include "render/Camera.hpp"
#include "render/ImGuiLayer.hpp"
#include "render/RenderGraph.hpp"
#include "render/RenderTargets.hpp"
#include "render/RendererStats.hpp"
#include "scene/Scene.hpp"
#include "spacetime/NBody.hpp"
#include "spacetime/Spacetime.hpp"
#include "spacetime/TovSolver.hpp"
#include "tools/GpuProfiler.hpp"
#include "vk/DeletionQueue.hpp"
#include "vk/Device.hpp"
#include "vk/FrameContext.hpp"
#include "vk/Image.hpp"
#include "vk/Memory.hpp"
#include "vk/PipelineCache.hpp"
#include "vk/Swapchain.hpp"
#include "vk/Validation.hpp"
#include "vk/VulkanContext.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <glm/vec4.hpp>

namespace lg {

struct RendererConfig {
    bool enable_validation{true};
    vk::ValidationOptions validation_options{};
    vk::ValidationReport* validation_report{nullptr};
    std::uint32_t shadow_resolution{render::default_shadow_resolution};
    std::optional<std::filesystem::path> gltf_scene_path{};
    std::optional<std::filesystem::path> scene_path{};
    spacetime::SpacetimeDemoMode spacetime_mode{
        spacetime::SpacetimeDemoMode::none};
    bool playground_ui{false};
    bool scene_workspace{false};
};

class Renderer {
  public:
    Renderer(Window& window, RendererConfig config);
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;
    Renderer(Renderer&&) = delete;
    Renderer& operator=(Renderer&&) = delete;

    void load_gltf_scene(const std::filesystem::path& path);
    void load_scene(const std::filesystem::path& path);
    [[nodiscard]] bool process_workspace_action();
    [[nodiscard]] bool process_scene_transition();
    [[nodiscard]] bool handle_workspace_escape() noexcept;
    void fixed_update(double timestep, const InputTick& input);
    [[nodiscard]] bool
    draw_frame(double delta_seconds,
               double elapsed_seconds,
               std::optional<double> interpolation = std::nullopt);
    void wait_idle() const;
    [[nodiscard]] const render::RendererStats& stats() const noexcept
    {
        return stats_;
    }

  private:
    static constexpr std::size_t frames_in_flight = 2;

    enum class SceneActivation { play, edit, transition, restore_edit };

    struct SceneWorkspace {
        render::WorkspaceMode mode{render::WorkspaceMode::welcome};
        std::optional<render::WorkspaceAction> pending{};
        std::filesystem::path source{};
        std::string label{};
        std::string error{};
        std::string status{};
        std::optional<scene::Scene> edit_snapshot{};
        std::optional<assets::GltfSceneAssets> retained_edit_assets{};
        Camera edit_camera{};
        bool unsaved{false};
    };

    void create_frame_contexts();
    void create_swapchain_sync();
    void create_depth_resources();
    void create_hdr_resources();
    void create_spacetime_target();
    void prepare_spacetime_pass();
    void advance_nbody(double delta_seconds);
    [[nodiscard]] spacetime::SpacetimeLensProjection
    spacetime_lens_projection(const CameraGpuData& camera_data) const;
    void update_post_process_descriptors();
    [[nodiscard]] passes::MeshPass::Descriptors prepare_mesh_descriptors(
        std::span<const render::MaterialHandle> scene_materials) const;
    void activate_scene(assets::GltfSceneAssets candidate,
                        const std::filesystem::path& path,
                        std::string_view source,
                        SceneActivation activation = SceneActivation::play);
    void open_workspace_scene(const std::filesystem::path& path,
                              render::WorkspaceMode mode);
    void play_workspace_scene();
    void stop_workspace_scene();
    void choose_exit_destination(scene::EntityId id);
    void open_workspace_demos();
    void start_scene_audio(std::span<const glm::mat4> matrices);
    void destroy_frame_contexts() noexcept;
    void destroy_swapchain_sync() noexcept;
    void recreate_swapchain();
    void update_stats(double delta_seconds);
    void frame_camera_to_scene(glm::vec4 bounds_sphere);
    void follow_player(glm::vec3 position);
    [[nodiscard]] scene::Scene& active_scene();
    [[nodiscard]] const scene::Scene& active_scene() const;
    void update_camera(double delta_seconds, const InputTick& input);
    [[nodiscard]] CameraGpuData
    update_camera_buffer(vk::FrameContext& frame,
                         double delta_seconds,
                         std::optional<double> interpolation);
    void update_lighting_buffer(vk::FrameContext& frame);
    [[nodiscard]] render::ShadowGpuData
    update_shadow_buffer(vk::FrameContext& frame,
                         std::span<const render::DrawPacket> draws);
    [[nodiscard]] render::RenderGraphImageStates
    record_command_buffer(VkCommandBuffer command_buffer,
                          std::uint32_t image_index,
                          const vk::FrameContext& frame,
                          std::span<const render::DrawPacket> draws,
                          const render::ShadowGpuData& shadow_data,
                          const CameraGpuData& camera_data,
                          const compute::SimulationStep& simulation_step,
                          double elapsed_seconds);

    Window& window_;
    const bool profile_validation_;
    vk::VulkanContext context_;
    vk::Device device_;
    tools::GpuProfiler gpu_profiler_;
    vk::Allocator allocator_;
    vk::Swapchain swapchain_;
    assets::AssetManager asset_manager_;
    physics::PhysicsWorld physics_{};
    audio::AudioWorld audio_{};
    gameplay::RoomGameplay gameplay_{};
    vk::PipelineCache pipeline_cache_{};
    assets::MaterialViewerAssets material_viewer_assets_{};
    assets::GltfSceneAssets scene_assets_{};
    render::SceneHandle scene_handle_{};
    std::filesystem::path scene_path_{};
    std::optional<std::filesystem::path> pending_scene_exit_{};
    std::string scene_exit_error_{};
    std::optional<SceneWorkspace> workspace_{};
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
    std::optional<passes::ComputeImagePass> compute_image_pass_{};
    std::optional<passes::PathTracePass> path_trace_pass_{};
    std::optional<passes::SpacetimePass> spacetime_pass_{};
    std::optional<passes::ParticlePass> particle_pass_{};
    std::unique_ptr<render::ImGuiLayer> imgui_layer_;
    std::array<vk::FrameContext, frames_in_flight> frames_{};
    vk::DeferredDeletionQueue deferred_deletions_{};
    render::RenderGraphImageStates image_states_{};
    std::uint64_t last_submission_{0};
    std::uint64_t completed_submission_{0};
    std::vector<VkSemaphore> image_render_finished_{};
    Camera camera_{};
    Camera previous_camera_{};
    CameraController camera_controller_{};
    double simulation_seconds_{0.0};
    tools::GpuFrameProfile gpu_profile_{};
    render::RendererStats stats_{};
    render::ShadowSettings shadow_settings_{};
    render::ToneMapSettings tone_map_settings_{};
    render::BloomSettings bloom_settings_{};
    compute::ComputeImageSettings compute_image_settings_{.enabled = false};
    rt::PathTraceSettings path_trace_settings_{};
    spacetime::SpacetimeSettings spacetime_settings_{};
    spacetime::SpacetimeBlackHolePreset spacetime_black_hole_preset_{};
    spacetime::NBodySettings nbody_settings_{
        .time_step = 1.0 / 480.0,
        .softening = 0.0001,
        .max_trail_points = 4608U,
    };
    spacetime::NBodyState nbody_state_{};
    double nbody_accumulator_{0.0};
    spacetime::TovProfile neutron_profile_{};
    compute::SimulationControls simulation_controls_{};
    compute::ParticleSimSettings particle_settings_{};
    render::EnvironmentSettings environment_settings_{};
    std::size_t current_frame_{0};
};

} // namespace lg
