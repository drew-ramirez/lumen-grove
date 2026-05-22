#include "raytracing/GltfRtPreview.hpp"

#include <utility>

namespace lg::rt {

namespace {

[[nodiscard]] bool has_rt_scene(const GltfRtSceneData& scene) noexcept
{
    return !scene.meshes.empty() && !scene.instances.empty();
}

[[nodiscard]] GltfRtPreviewPlan make_plan(GltfRtPreviewRequest request,
                                          GltfRtPreviewMode selected,
                                          std::string status)
{
    return GltfRtPreviewPlan{
        .requested_mode = request.requested_mode,
        .selected_mode = selected,
        .use_raster = selected == GltfRtPreviewMode::raster,
        .use_rt_pipeline = selected == GltfRtPreviewMode::ray_traced_primary,
        .use_ray_query = selected == GltfRtPreviewMode::hybrid_ray_query,
        .use_compute_path_tracer =
            selected == GltfRtPreviewMode::compute_path_traced,
        .status = std::move(status),
    };
}

[[nodiscard]] GltfRtPreviewPlan
fallback_plan(const RayTracingCapabilities& capabilities,
              GltfRtPreviewRequest request,
              std::string reason)
{
    GltfRtPreviewPlan plan{};
    if (request.fallback == GltfRtPreviewFallback::compute_path_traced &&
        capabilities.compute_path_tracer_available) {
        plan = make_plan(request,
                         GltfRtPreviewMode::compute_path_traced,
                         "using compute path tracing fallback");
    } else if (request.raster_available &&
               request.fallback != GltfRtPreviewFallback::unavailable) {
        plan = make_plan(
            request, GltfRtPreviewMode::raster, "using raster fallback");
    } else {
        plan = make_plan(request, GltfRtPreviewMode::unavailable, reason);
    }
    plan.warnings.push_back(std::move(reason));
    return plan;
}

} // namespace

GltfRtPreviewPlan
plan_gltf_rt_preview_mode(const RayTracingCapabilities& capabilities,
                          const GltfRtSceneData& scene,
                          GltfRtPreviewRequest request)
{
    if (!request.shaders_compiled) {
        return fallback_plan(capabilities, request, "preview shaders missing");
    }
    if (request.requested_mode != GltfRtPreviewMode::raster &&
        !has_rt_scene(scene)) {
        return fallback_plan(capabilities, request, "glTF RT scene is empty");
    }

    switch (request.requested_mode) {
    case GltfRtPreviewMode::raster:
        if (request.raster_available) {
            return make_plan(request, GltfRtPreviewMode::raster, "raster");
        }
        return fallback_plan(capabilities, request, "raster unavailable");
    case GltfRtPreviewMode::ray_traced_primary:
        if (supports_ray_tracing_pipeline(capabilities)) {
            return make_plan(
                request, GltfRtPreviewMode::ray_traced_primary, "RT primary");
        }
        return fallback_plan(
            capabilities, request, "RT pipeline unavailable for glTF preview");
    case GltfRtPreviewMode::hybrid_ray_query:
        if (supports_ray_query(capabilities)) {
            return make_plan(
                request, GltfRtPreviewMode::hybrid_ray_query, "hybrid RT");
        }
        return fallback_plan(
            capabilities, request, "ray query unavailable for glTF preview");
    case GltfRtPreviewMode::compute_path_traced:
        if (capabilities.compute_path_tracer_available) {
            return make_plan(request,
                             GltfRtPreviewMode::compute_path_traced,
                             "compute path tracing");
        }
        return fallback_plan(
            capabilities, request, "compute path tracer unavailable");
    case GltfRtPreviewMode::unavailable:
        break;
    }

    return fallback_plan(capabilities, request, "preview mode unavailable");
}

GltfRtPreviewTransition
evaluate_gltf_rt_preview_transition(GltfRtPreviewMode previous,
                                    GltfRtPreviewMode next,
                                    bool scene_changed,
                                    bool material_changed) noexcept
{
    const bool touches_path_tracer =
        previous == GltfRtPreviewMode::compute_path_traced ||
        next == GltfRtPreviewMode::compute_path_traced;
    const bool touches_hardware_rt =
        next == GltfRtPreviewMode::ray_traced_primary ||
        next == GltfRtPreviewMode::hybrid_ray_query;
    return GltfRtPreviewTransition{
        .reset_path_trace_history = (previous != next && touches_path_tracer) ||
                                    scene_changed || material_changed,
        .rebuild_rt_scene =
            touches_hardware_rt && (scene_changed || material_changed),
        .preserve_raster_pipeline = true,
    };
}

std::string gltf_rt_preview_mode_name(GltfRtPreviewMode mode)
{
    switch (mode) {
    case GltfRtPreviewMode::unavailable:
        return "unavailable";
    case GltfRtPreviewMode::raster:
        return "raster";
    case GltfRtPreviewMode::ray_traced_primary:
        return "RT primary";
    case GltfRtPreviewMode::hybrid_ray_query:
        return "hybrid ray query";
    case GltfRtPreviewMode::compute_path_traced:
        return "compute path traced";
    }
    return "unknown";
}

} // namespace lg::rt
