#pragma once

#include "raytracing/RayTracingCapabilities.hpp"
#include "raytracing/RaygenDebugImage.hpp"

#include <cstdint>
#include <string>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <volk.h>

namespace lg::rt {

struct PathTraceUniforms {
    std::uint32_t frame_index{0U};
    std::uint32_t accumulated_samples{0U};
    std::uint32_t max_bounces{1U};
    std::uint32_t rng_seed{1U};
    std::uint32_t debug_mode{0U};
    std::uint32_t direct_light_sampling{1U};
    std::uint32_t multiple_importance_sampling{1U};
    std::uint32_t _pad{0U};
};

struct PathTraceTargetsUsage {
    VkImageUsageFlags raw_radiance{VK_IMAGE_USAGE_STORAGE_BIT |
                                   VK_IMAGE_USAGE_SAMPLED_BIT};
    VkImageUsageFlags accumulation{VK_IMAGE_USAGE_STORAGE_BIT |
                                   VK_IMAGE_USAGE_SAMPLED_BIT};
    VkImageUsageFlags guides{VK_IMAGE_USAGE_STORAGE_BIT |
                             VK_IMAGE_USAGE_SAMPLED_BIT};
};

enum class PathTraceSamplingDebugMode {
    none,
    rng_noise,
    pixel_hash,
    hemisphere_z,
};
struct PathTraceSettings {
    bool enabled{false};
    bool denoise_enabled{true};
    bool show_raw_output{true};
    RaygenDebugExtent extent{};
    std::uint32_t samples_per_frame{1U};
    std::uint32_t max_bounces{2U};
    std::uint32_t rng_seed{1U};
    std::uint32_t frame_index{0U};
    std::uint32_t accumulated_samples{0U};
    std::uint32_t denoise_radius{1U};
    PathTraceSamplingDebugMode debug_mode{PathTraceSamplingDebugMode::none};
    bool direct_light_sampling{true};
    bool multiple_importance_sampling{true};
};

struct PathTraceDispatchPlan {
    bool should_dispatch{false};
    std::string skip_reason{};
    PathTraceSettings settings{};
    PathTraceTargetsUsage targets{};
};

struct AnalyticPathTraceSphere {
    glm::vec3 center{0.0F, 0.0F, 0.0F};
    float radius{1.0F};
    glm::vec3 albedo{0.8F, 0.3F, 0.2F};
};

struct AnalyticPathTraceScene {
    AnalyticPathTraceSphere sphere{};
    float ground_y{-1.0F};
    glm::vec3 ground_albedo{0.55F, 0.55F, 0.5F};
    glm::vec3 sky_color{0.08F, 0.12F, 0.2F};
};

struct PathTraceHistoryKey {
    RaygenDebugExtent extent{};
    std::uint64_t camera_revision{0U};
    std::uint64_t scene_revision{0U};
    std::uint64_t material_revision{0U};
    std::uint64_t lighting_revision{0U};
    std::uint64_t denoiser_revision{0U};
};

struct PathTraceAccumulationState {
    PathTraceHistoryKey key{};
    std::uint32_t accumulated_samples{0U};
};

struct PathTraceAccumulationReset {
    bool should_reset{false};
    std::vector<std::string> reasons{};
};

enum class PathTraceMaterialType {
    diffuse,
    metal,
    dielectric_placeholder,
    emissive,
};

struct PathTraceMaterial {
    PathTraceMaterialType type{PathTraceMaterialType::diffuse};
    glm::vec3 albedo{0.8F, 0.8F, 0.8F};
    glm::vec3 emission{0.0F};
    float roughness{0.5F};
    float metallic{0.0F};
};

struct PathTraceDirectLightSettings {
    bool direct_light_sampling{true};
    bool multiple_importance_sampling{true};
    float bsdf_pdf{0.5F};
    float light_pdf{0.5F};
};

[[nodiscard]] PathTraceDispatchPlan
plan_compute_path_trace_dispatch(const RayTracingCapabilities& capabilities,
                                 PathTraceSettings settings) noexcept;
[[nodiscard]] PathTraceUniforms
make_path_trace_uniforms(const PathTraceDispatchPlan& plan,
                         std::uint32_t frame_index,
                         std::uint32_t accumulated_samples) noexcept;
[[nodiscard]] AnalyticPathTraceScene
make_default_analytic_path_trace_scene() noexcept;
[[nodiscard]] glm::vec3
sample_analytic_path_trace_scene(const AnalyticPathTraceScene& scene,
                                 glm::vec3 ray_origin,
                                 glm::vec3 ray_direction) noexcept;
[[nodiscard]] PathTraceAccumulationReset
evaluate_path_trace_accumulation_reset(const PathTraceHistoryKey& previous,
                                       const PathTraceHistoryKey& current);
[[nodiscard]] glm::vec3 accumulate_hdr_sample(glm::vec3 previous_average,
                                              glm::vec3 sample,
                                              std::uint32_t previous_samples);
[[nodiscard]] std::uint32_t path_trace_pcg_hash(std::uint32_t value) noexcept;
[[nodiscard]] float path_trace_random01(std::uint32_t& state) noexcept;
[[nodiscard]] glm::vec3 cosine_weighted_hemisphere_sample(float u0,
                                                          float u1) noexcept;
[[nodiscard]] glm::vec3
path_trace_sampling_debug_color(PathTraceSamplingDebugMode mode,
                                std::uint32_t pixel_x,
                                std::uint32_t pixel_y,
                                std::uint32_t frame_index,
                                std::uint32_t seed) noexcept;
[[nodiscard]] float
mis_power_heuristic(float first_pdf, float second_pdf, bool enabled) noexcept;
[[nodiscard]] glm::vec3 shade_path_trace_direct_light(
    const PathTraceMaterial& material,
    glm::vec3 light_radiance,
    float normal_dot_light,
    const PathTraceDirectLightSettings& settings) noexcept;

} // namespace lg::rt
