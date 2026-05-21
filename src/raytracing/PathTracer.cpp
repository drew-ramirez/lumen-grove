#include "raytracing/PathTracer.hpp"

namespace lg::rt {

PathTraceDispatchPlan
plan_compute_path_trace_dispatch(const RayTracingCapabilities& capabilities,
                                 PathTraceSettings settings) noexcept
{
    if (!capabilities.compute_path_tracer_available) {
        return PathTraceDispatchPlan{
            .skip_reason = "compute path tracer unavailable",
            .settings = settings,
        };
    }
    if (settings.extent.width == 0U || settings.extent.height == 0U) {
        return PathTraceDispatchPlan{
            .skip_reason = "compute path tracer requires a non-zero extent",
            .settings = settings,
        };
    }
    if (settings.samples_per_frame == 0U || settings.max_bounces == 0U) {
        return PathTraceDispatchPlan{
            .skip_reason =
                "compute path tracer requires samples and bounce count",
            .settings = settings,
        };
    }
    if (settings.rng_seed == 0U) {
        settings.rng_seed = 1U;
    }
    return PathTraceDispatchPlan{
        .should_dispatch = true,
        .settings = settings,
    };
}

PathTraceUniforms
make_path_trace_uniforms(const PathTraceDispatchPlan& plan,
                         std::uint32_t frame_index,
                         std::uint32_t accumulated_samples) noexcept
{
    return PathTraceUniforms{
        .frame_index = frame_index,
        .accumulated_samples = accumulated_samples,
        .max_bounces = plan.settings.max_bounces,
        .rng_seed = plan.settings.rng_seed,
    };
}

} // namespace lg::rt
