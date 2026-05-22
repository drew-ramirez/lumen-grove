#include "passes/DenoisePass.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include <glm/geometric.hpp>

namespace lg::passes {

namespace {

[[nodiscard]] float luminance(glm::vec3 color) noexcept
{
    return glm::dot(color, glm::vec3{0.2126F, 0.7152F, 0.0722F});
}

} // namespace

DenoiseGuidePlan plan_denoise_guides(DenoiseSettings settings,
                                     bool raw_radiance_available,
                                     bool guides_available)
{
    if (!settings.enabled) {
        return DenoiseGuidePlan{
            .skip_reason = "denoiser disabled",
            .settings = settings,
        };
    }
    if (!settings.keep_raw_output) {
        return DenoiseGuidePlan{
            .skip_reason = "denoiser requires raw output view",
            .settings = settings,
        };
    }
    if (!raw_radiance_available) {
        return DenoiseGuidePlan{
            .skip_reason = "denoiser requires raw radiance",
            .settings = settings,
        };
    }
    if (!guides_available) {
        return DenoiseGuidePlan{
            .skip_reason = "denoiser requires guide buffers",
            .settings = settings,
        };
    }
    settings.iterations = std::max(settings.iterations, 1U);
    settings.radius = std::max(settings.radius, 1U);
    return DenoiseGuidePlan{
        .should_denoise = true,
        .settings = settings,
    };
}

float denoise_guide_edge_weight(const DenoiseGuidePixel& center,
                                const DenoiseGuidePixel& neighbor,
                                const DenoiseSettings& settings) noexcept
{
    float weight = 1.0F;
    if (settings.use_object_id && center.object_id != neighbor.object_id) {
        return 0.0F;
    }
    if (settings.use_depth) {
        weight *= std::exp(-std::abs(center.depth - neighbor.depth) * 32.0F);
    }
    if (settings.use_normal) {
        weight *=
            std::clamp(glm::dot(center.normal, neighbor.normal), 0.0F, 1.0F);
    }
    if (settings.use_albedo) {
        weight *= std::exp(-glm::length(center.albedo - neighbor.albedo));
    }
    return std::clamp(weight, 0.0F, 1.0F);
}

glm::vec3
spatial_denoise_weighted_average(std::span<const glm::vec3> colors,
                                 std::span<const float> weights) noexcept
{
    if (colors.empty() || colors.size() != weights.size()) {
        return glm::vec3{0.0F};
    }

    glm::vec3 sum{0.0F};
    float weight_sum = 0.0F;
    for (std::size_t index = 0; index < colors.size(); ++index) {
        const float weight = std::max(weights[index], 0.0F);
        sum += colors[index] * weight;
        weight_sum += weight;
    }

    if (weight_sum <= 0.0F) {
        return glm::vec3{0.0F};
    }
    return sum / weight_sum;
}

DenoiseComparison
compare_spatial_denoise_result(glm::vec3 raw_color,
                               glm::vec3 denoised_color,
                               float visible_threshold) noexcept
{
    const float delta = luminance(denoised_color) - luminance(raw_color);
    return DenoiseComparison{
        .luminance_delta = delta,
        .visibly_changed = std::abs(delta) >= std::max(visible_threshold, 0.0F),
    };
}

TemporalDenoiseRejection
evaluate_temporal_denoise_rejection(const TemporalDenoiseHistorySample& current,
                                    const TemporalDenoiseHistorySample& history,
                                    const TemporalDenoiseThresholds& thresholds)
{
    TemporalDenoiseRejection rejection{};
    auto reject_for = [&rejection](std::string reason) {
        rejection.reject = true;
        rejection.reasons.emplace_back(std::move(reason));
    };

    if (current.camera_cut || history.camera_cut) {
        reject_for("camera cut");
    }
    if (current.disoccluded || history.disoccluded) {
        reject_for("disocclusion");
    }
    if (thresholds.reject_object_id_changes &&
        current.object_id != history.object_id) {
        reject_for("object id");
    }

    const float max_depth_delta = std::max(thresholds.max_depth_delta, 0.0F);
    if (std::abs(current.depth - history.depth) > max_depth_delta) {
        reject_for("depth");
    }

    const float min_normal_dot =
        std::clamp(thresholds.min_normal_dot, 0.0F, 1.0F);
    const float normal_dot = glm::dot(glm::normalize(current.normal),
                                      glm::normalize(history.normal));
    if (normal_dot < min_normal_dot) {
        reject_for("normal");
    }

    const float max_motion_pixels =
        std::max(thresholds.max_motion_pixels, 0.0F);
    if (current.motion_pixels > max_motion_pixels ||
        history.motion_pixels > max_motion_pixels) {
        reject_for("motion");
    }

    return rejection;
}

} // namespace lg::passes
