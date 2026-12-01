#pragma once

#include <array>
#include <cstdint>
#include <span>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace lg::render {

inline constexpr std::uint32_t max_directional_lights = 2;
inline constexpr std::uint32_t max_point_lights = 8;

struct DirectionalLight {
    glm::vec3 direction{-0.35F, -0.8F, -0.45F};
    float intensity{1.0F};
    glm::vec3 color{1.0F, 0.96F, 0.88F};
};

struct PointLight {
    glm::vec3 position{0.0F, 1.0F, 0.0F};
    float radius{3.0F};
    glm::vec3 color{1.0F, 1.0F, 1.0F};
    float intensity{1.0F};
};

struct GpuDirectionalLight {
    glm::vec4 direction_intensity{0.0F, -1.0F, 0.0F, 0.0F};
    glm::vec4 color{0.0F, 0.0F, 0.0F, 0.0F};
};

struct GpuPointLight {
    glm::vec4 position_radius{0.0F, 0.0F, 0.0F, 0.0F};
    glm::vec4 color_intensity{0.0F, 0.0F, 0.0F, 0.0F};
};

struct LightingGpuData {
    std::array<GpuDirectionalLight, max_directional_lights>
        directional_lights{};
    std::array<GpuPointLight, max_point_lights> point_lights{};
    glm::uvec4 counts{0, 0, 0, 0};
    glm::vec2 ibl_parameters{1.0F, 0.35F};
    std::uint32_t material_debug_mode{0};
    std::uint32_t padding{0};
};

static_assert(sizeof(GpuDirectionalLight) == 32);
static_assert(sizeof(GpuPointLight) == 32);
static_assert(sizeof(LightingGpuData) % 16 == 0);

[[nodiscard]] LightingGpuData
build_lighting_gpu_data(std::span<const DirectionalLight> directional_lights,
                        std::span<const PointLight> point_lights);

} // namespace lg::render
