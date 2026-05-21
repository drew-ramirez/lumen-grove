#pragma once

#include <cstdint>
#include <string>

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

[[nodiscard]] DenoiseGuidePlan plan_denoise_guides(DenoiseSettings settings,
                                                   bool raw_radiance_available,
                                                   bool guides_available);
[[nodiscard]] float
denoise_guide_edge_weight(const DenoiseGuidePixel& center,
                          const DenoiseGuidePixel& neighbor,
                          const DenoiseSettings& settings) noexcept;

} // namespace lg::passes
