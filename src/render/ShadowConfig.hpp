#pragma once

#include "render/DrawPacket.hpp"
#include "render/Lighting.hpp"

#include <cstdint>
#include <span>

#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

namespace lg::render {

inline constexpr std::uint32_t default_shadow_resolution = 1024;
inline constexpr std::uint32_t min_shadow_resolution = 256;
inline constexpr std::uint32_t max_shadow_resolution = 4096;

[[nodiscard]] std::uint32_t
clamp_shadow_resolution(std::uint32_t resolution) noexcept;

struct ShadowSettings {
    bool enabled{true};
    float depth_bias{0.004F};
    float normal_bias_texels{1.0F};
    float slope_bias{1.0F};
};

struct ShadowGpuData {
    glm::mat4 light_view_projection{1.0F};
    glm::vec4 parameters{1.0F, 0.004F, 0.0F, 0.0F};
};

static_assert(sizeof(ShadowGpuData) % 16 == 0);

[[nodiscard]] ShadowGpuData
shadow_gpu_data(std::span<const DirectionalLight> directional_lights,
                const ShadowSettings& settings,
                std::span<const DrawPacket> draws = {},
                std::uint32_t resolution = default_shadow_resolution);

} // namespace lg::render
