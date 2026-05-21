#include "raytracing/PathTracer.hpp"

#include <algorithm>
#include <cmath>

#include <glm/geometric.hpp>

namespace lg::rt {
namespace {

[[nodiscard]] bool intersect_sphere(const AnalyticPathTraceSphere& sphere,
                                    glm::vec3 origin,
                                    glm::vec3 direction,
                                    float& t) noexcept
{
    const glm::vec3 oc = origin - sphere.center;
    const float a = glm::dot(direction, direction);
    const float half_b = glm::dot(oc, direction);
    const float c = glm::dot(oc, oc) - sphere.radius * sphere.radius;
    const float discriminant = half_b * half_b - a * c;
    if (discriminant < 0.0F) {
        return false;
    }
    const float root = (-half_b - std::sqrt(discriminant)) / a;
    if (root <= 0.001F) {
        return false;
    }
    t = root;
    return true;
}

} // namespace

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

AnalyticPathTraceScene make_default_analytic_path_trace_scene() noexcept
{
    return AnalyticPathTraceScene{};
}

glm::vec3 sample_analytic_path_trace_scene(const AnalyticPathTraceScene& scene,
                                           glm::vec3 ray_origin,
                                           glm::vec3 ray_direction) noexcept
{
    const glm::vec3 direction = glm::normalize(ray_direction);
    float sphere_t = 0.0F;
    if (intersect_sphere(scene.sphere, ray_origin, direction, sphere_t)) {
        const glm::vec3 hit = ray_origin + direction * sphere_t;
        const glm::vec3 normal = glm::normalize(hit - scene.sphere.center);
        const glm::vec3 light = glm::normalize(glm::vec3{-0.4F, 1.0F, -0.2F});
        const float lambert = std::clamp(glm::dot(normal, light), 0.1F, 1.0F);
        return scene.sphere.albedo * lambert;
    }
    if (direction.y < -0.001F) {
        const float t = (scene.ground_y - ray_origin.y) / direction.y;
        if (t > 0.001F) {
            return scene.ground_albedo * 0.55F;
        }
    }
    const float sky = std::clamp(direction.y * 0.5F + 0.5F, 0.0F, 1.0F);
    return scene.sky_color * (0.5F + sky);
}

PathTraceAccumulationReset
evaluate_path_trace_accumulation_reset(const PathTraceHistoryKey& previous,
                                       const PathTraceHistoryKey& current)
{
    PathTraceAccumulationReset reset{};
    if (previous.extent.width != current.extent.width ||
        previous.extent.height != current.extent.height) {
        reset.reasons.emplace_back("resolution");
    }
    if (previous.camera_revision != current.camera_revision) {
        reset.reasons.emplace_back("camera");
    }
    if (previous.scene_revision != current.scene_revision) {
        reset.reasons.emplace_back("scene");
    }
    if (previous.material_revision != current.material_revision) {
        reset.reasons.emplace_back("material");
    }
    if (previous.lighting_revision != current.lighting_revision) {
        reset.reasons.emplace_back("lighting");
    }
    if (previous.denoiser_revision != current.denoiser_revision) {
        reset.reasons.emplace_back("denoiser");
    }
    reset.should_reset = !reset.reasons.empty();
    return reset;
}

glm::vec3 accumulate_hdr_sample(glm::vec3 previous_average,
                                glm::vec3 sample,
                                std::uint32_t previous_samples)
{
    const float count = static_cast<float>(previous_samples);
    return (previous_average * count + sample) / (count + 1.0F);
}

} // namespace lg::rt
