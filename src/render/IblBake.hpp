#pragma once

#include "assets/ImageLoader.hpp"

#include <cstdint>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace lg::render {

struct LinearCubemapLevel {
    std::uint32_t size{0};
    std::vector<glm::vec3> texels{};
};

struct IblCubemaps {
    LinearCubemapLevel irradiance{};
    std::vector<LinearCubemapLevel> prefiltered{};
};

inline constexpr std::uint32_t ibl_irradiance_size = 8;
inline constexpr std::uint32_t ibl_prefilter_size = 16;
inline constexpr std::uint32_t ibl_brdf_lut_size = 64;

[[nodiscard]] IblCubemaps
bake_ibl_cubemaps(const assets::CubemapImageData& srgb_cubemap);
[[nodiscard]] std::vector<glm::vec2> bake_ggx_brdf_lut(std::uint32_t size);

} // namespace lg::render
