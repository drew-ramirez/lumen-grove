#pragma once

#include "raytracing/GltfRtScene.hpp"
#include "raytracing/RayTracingCapabilities.hpp"

#include <string>
#include <vector>

namespace lg::rt {

enum class GltfRtPreviewMode {
    unavailable,
    raster,
    ray_traced_primary,
    hybrid_ray_query,
    compute_path_traced,
};

enum class GltfRtPreviewFallback {
    raster,
    compute_path_traced,
    unavailable,
};

struct GltfRtPreviewRequest {
    GltfRtPreviewMode requested_mode{GltfRtPreviewMode::raster};
    GltfRtPreviewFallback fallback{GltfRtPreviewFallback::raster};
    bool raster_available{true};
    bool shaders_compiled{true};
};

struct GltfRtPreviewPlan {
    GltfRtPreviewMode requested_mode{GltfRtPreviewMode::raster};
    GltfRtPreviewMode selected_mode{GltfRtPreviewMode::raster};
    bool use_raster{true};
    bool use_rt_pipeline{false};
    bool use_ray_query{false};
    bool use_compute_path_tracer{false};
    std::string status{};
    std::vector<std::string> warnings{};
};

struct GltfRtPreviewTransition {
    bool reset_path_trace_history{false};
    bool rebuild_rt_scene{false};
    bool preserve_raster_pipeline{true};
};

[[nodiscard]] GltfRtPreviewPlan
plan_gltf_rt_preview_mode(const RayTracingCapabilities& capabilities,
                          const GltfRtSceneData& scene,
                          GltfRtPreviewRequest request);
[[nodiscard]] GltfRtPreviewTransition
evaluate_gltf_rt_preview_transition(GltfRtPreviewMode previous,
                                    GltfRtPreviewMode next,
                                    bool scene_changed = false,
                                    bool material_changed = false) noexcept;
[[nodiscard]] std::string gltf_rt_preview_mode_name(GltfRtPreviewMode mode);

} // namespace lg::rt
