#include "passes/DenoisePass.hpp"

#include <algorithm>
#include <cmath>

#include <glm/geometric.hpp>

namespace lg::passes {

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

} // namespace lg::passes
