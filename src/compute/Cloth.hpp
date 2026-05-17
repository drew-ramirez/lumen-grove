#pragma once

#include "compute/StorageBuffer.hpp"

#include <cstdint>
#include <vector>

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace lg::compute {

struct ClothSettings {
    std::uint32_t columns{32U};
    std::uint32_t rows{24U};
    float spacing{0.12F};
    float stiffness{0.85F};
    glm::vec3 origin{-1.8F, 1.4F, 0.0F};
    bool pin_top_corners{true};
};

struct ClothParticle {
    glm::vec4 position_mass{};
    glm::vec4 previous_position_pin{};
};

struct ClothConstraint {
    std::uint32_t particle_a{0U};
    std::uint32_t particle_b{0U};
    float rest_length{0.0F};
    float stiffness{1.0F};
};

struct ClothGridDesc {
    std::uint32_t columns{1U};
    std::uint32_t rows{1U};
    std::uint32_t particle_count{1U};
    std::uint32_t structural_constraint_count{0U};
    StorageBufferDesc particle_buffer{};
    StorageBufferDesc constraint_buffer{};
};

[[nodiscard]] ClothSettings
clamp_cloth_settings(ClothSettings settings) noexcept;
[[nodiscard]] ClothGridDesc
make_cloth_grid_desc(const ClothSettings& settings) noexcept;
[[nodiscard]] std::uint32_t cloth_particle_index(
    std::uint32_t x, std::uint32_t y, const ClothSettings& settings) noexcept;
[[nodiscard]] ClothParticle make_cloth_particle(
    std::uint32_t x, std::uint32_t y, const ClothSettings& settings) noexcept;
[[nodiscard]] std::vector<ClothConstraint>
make_structural_cloth_constraints(const ClothSettings& settings);

} // namespace lg::compute
