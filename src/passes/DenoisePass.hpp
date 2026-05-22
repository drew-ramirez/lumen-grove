#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include <glm/vec3.hpp>

namespace lg::passes {

struct DenoiseGuidePixel {
    glm::vec3 albedo{1.0F};
    glm::vec3 normal{0.0F, 1.0F, 0.0F};
    float depth{1.0F};
    float variance{0.0F};
    std::uint32_t object_id{0U};
};

struct DenoiseSettings {
    bool enabled{false};
    bool keep_raw_output{true};
    bool use_albedo{true};
    bool use_normal{true};
    bool use_depth{true};
    bool use_object_id{true};
    std::uint32_t iterations{1U};
    std::uint32_t radius{1U};
};

struct DenoiseGuidePlan {
    bool should_denoise{false};
    std::string skip_reason{};
    DenoiseSettings settings{};
};

struct DenoiseComparison {
    float luminance_delta{0.0F};
    bool visibly_changed{false};
};

struct TemporalDenoiseHistorySample {
    float depth{1.0F};
    glm::vec3 normal{0.0F, 1.0F, 0.0F};
    std::uint32_t object_id{0U};
    float motion_pixels{0.0F};
    bool disoccluded{false};
    bool camera_cut{false};
};

struct TemporalDenoiseThresholds {
    float max_depth_delta{0.01F};
    float min_normal_dot{0.95F};
    float max_motion_pixels{2.0F};
    bool reject_object_id_changes{true};
};

struct TemporalDenoiseRejection {
    bool reject{false};
    std::vector<std::string> reasons{};
};

[[nodiscard]] DenoiseGuidePlan plan_denoise_guides(DenoiseSettings settings,
                                                   bool raw_radiance_available,
                                                   bool guides_available);
[[nodiscard]] float
denoise_guide_edge_weight(const DenoiseGuidePixel& center,
                          const DenoiseGuidePixel& neighbor,
                          const DenoiseSettings& settings) noexcept;
[[nodiscard]] glm::vec3
spatial_denoise_weighted_average(std::span<const glm::vec3> colors,
                                 std::span<const float> weights) noexcept;
[[nodiscard]] DenoiseComparison
compare_spatial_denoise_result(glm::vec3 raw_color,
                               glm::vec3 denoised_color,
                               float visible_threshold = 0.02F) noexcept;
[[nodiscard]] TemporalDenoiseRejection evaluate_temporal_denoise_rejection(
    const TemporalDenoiseHistorySample& current,
    const TemporalDenoiseHistorySample& history,
    const TemporalDenoiseThresholds& thresholds = {});

} // namespace lg::passes
