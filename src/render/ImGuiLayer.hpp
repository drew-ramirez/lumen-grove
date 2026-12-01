#pragma once

#include "compute/ComputeImage.hpp"
#include "compute/ParticleSim.hpp"
#include "compute/SimulationControls.hpp"
#include "raytracing/PathTracer.hpp"
#include "render/DebugProfilerPanel.hpp"
#include "render/Materials.hpp"
#include "render/RenderTargets.hpp"
#include "render/SceneInspectorPanel.hpp"
#include "render/SceneWorkspacePanel.hpp"
#include "render/ShadowConfig.hpp"
#include "spacetime/Spacetime.hpp"

#include <volk.h>

#include <cstdint>
#include <memory>
#include <span>

struct GLFWwindow;
struct ImGuiContext;

namespace lg::assets {
class AssetManager;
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
    std::uint32_t min_image_count{2};
    std::uint32_t image_count{2};
    bool playground_ui{false};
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
    // Keep the device idle while replacing or releasing preview descriptors.
    void set_shadow_debug_image(VkSampler sampler,
                                VkImageView image_view,
                                VkImageLayout image_layout);
    void set_compute_debug_image(VkSampler sampler,
                                 VkImageView image_view,
                                 VkImageLayout image_layout);
    void set_path_trace_debug_images(VkSampler sampler,
                                     VkImageView raw_view,
                                     VkImageView denoised_view,
                                     VkImageLayout image_layout);
    void build_rendering_panel(ToneMapSettings& tone_map,
                               BloomSettings& bloom,
                               ShadowSettings& shadows,
                               EnvironmentSettings& environment,
                               rt::PathTraceSettings& path_trace,
                               spacetime::SpacetimeSettings& spacetime,
                               MaterialGpuData* preview_material);
    void build_profiler_panel(const RendererStats& stats);
    void build_assets_panel(const assets::AssetManager& assets);
    void build_scene_panel(scene::SceneWorld& scene,
                           const CameraGpuData& camera,
                           VkExtent2D extent,
                           double elapsed_seconds,
                           std::span<const scene::WorldTransform> poses,
                           bool edit_lights);
    [[nodiscard]] std::optional<WorkspaceAction>
    build_workspace(WorkspaceMode mode,
                    scene::SceneWorld& scene,
                    std::string_view scene_label,
                    std::string_view version,
                    std::string_view error,
                    std::string_view status,
                    bool unsaved);
    [[nodiscard]] bool consume_workspace_edit() noexcept;
    [[nodiscard]] scene::EntityId workspace_selection() const noexcept
    {
        return workspace_panel_.selection();
    }
    void open_rendering() noexcept
    {
        show_rendering_ = true;
    }
    void on_scene_replaced() noexcept;
    void build_player_controls(bool preview,
                               std::string_view room_name,
                               bool switch_in_reach,
                               std::string_view exit_error);
    void build_playground_panel(compute::ComputeImageSettings& compute_image,
                                compute::ParticleSimSettings& particles,
                                compute::SimulationControls& simulation);
    void render(VkCommandBuffer command_buffer,
                VkImageView image_view,
                VkExtent2D extent);
    void clear_debug_images() noexcept;
    void on_swapchain_recreated(VkFormat color_format,
                                std::uint32_t image_count);

    [[nodiscard]] bool wants_keyboard() const noexcept;
    [[nodiscard]] bool wants_mouse() const noexcept;
    [[nodiscard]] bool profiling() const noexcept
    {
        return show_hud_ || show_profiler_;
    }
    [[nodiscard]] bool profiler_open() const noexcept
    {
        return show_profiler_;
    }
    [[nodiscard]] bool rendering_open() const noexcept
    {
        return show_rendering_;
    }
    [[nodiscard]] bool playground_open() const noexcept
    {
        return show_playground_;
    }
    [[nodiscard]] MaterialDebugMode material_debug_mode() const noexcept;

  private:
    void initialize_vulkan();
    void set_debug_image(VkDescriptorSet& descriptor,
                         VkSampler sampler,
                         VkImageView image_view,
                         VkImageLayout image_layout);
    void destroy() noexcept;

    ImGuiLayerCreateInfo create_info_{};
    ImGuiContext* context_{nullptr};
    VkDescriptorPool descriptor_pool_{VK_NULL_HANDLE};
    VkDescriptorSet shadow_debug_descriptor_{VK_NULL_HANDLE};
    VkDescriptorSet compute_debug_descriptor_{VK_NULL_HANDLE};
    VkDescriptorSet path_trace_raw_descriptor_{VK_NULL_HANDLE};
    VkDescriptorSet path_trace_denoised_descriptor_{VK_NULL_HANDLE};
    DebugProfilerPanel profiler_{};
    SceneInspectorPanel inspector_{};
    SceneWorkspacePanel workspace_panel_{};
    std::unique_ptr<assets::AssetDebugSnapshot> asset_snapshot_{};
    bool show_tools_{false};
    bool show_hud_{false};
    bool show_scene_{false};
    bool show_profiler_{false};
    bool show_rendering_{false};
    bool show_assets_{false};
    bool show_playground_{false};
    int rendering_view_{0};
};

} // namespace lg::render
