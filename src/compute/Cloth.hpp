#pragma once

#include "compute/Dispatch.hpp"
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

struct ClothSolveSettings {
    float dt{1.0F / 60.0F};
    float damping{0.985F};
    glm::vec3 gravity{0.0F, -9.8F, 0.0F};
    std::uint32_t iterations{6U};
};

struct ClothSolveStats {
    std::uint32_t particle_count{0U};
    std::uint32_t constraint_count{0U};
    DispatchGroups integrate_groups{};
    DispatchGroups constraint_groups{};
    std::uint32_t iterations{0U};
};

struct ClothRenderSettings {
    bool enabled{true};
    bool wireframe{true};
    float world_scale{3.0F};
    float point_size{4.0F};
};

struct ClothRenderStats {
    std::uint32_t particle_count{0U};
    std::uint32_t structural_line_index_count{0U};
    std::uint32_t point_vertex_count{0U};
    float world_scale{1.0F};
    bool render_enabled{false};
};

struct ClothConstraintSolveResult {
    ClothParticle particle_a{};
    ClothParticle particle_b{};
    float error_before{0.0F};
    bool moved{false};
};

[[nodiscard]] ClothSettings
clamp_cloth_settings(ClothSettings settings) noexcept;
[[nodiscard]] ClothSolveSettings
clamp_cloth_solve_settings(ClothSolveSettings settings) noexcept;
[[nodiscard]] ClothRenderSettings
clamp_cloth_render_settings(ClothRenderSettings settings) noexcept;
[[nodiscard]] ClothGridDesc
make_cloth_grid_desc(const ClothSettings& settings) noexcept;
[[nodiscard]] ClothSolveStats
make_cloth_solve_stats(const ClothSettings& settings,
                       const ClothSolveSettings& solve_settings) noexcept;
[[nodiscard]] ClothRenderStats
make_cloth_render_stats(const ClothSettings& settings,
                        const ClothRenderSettings& render_settings) noexcept;
[[nodiscard]] std::uint32_t cloth_particle_index(
    std::uint32_t x, std::uint32_t y, const ClothSettings& settings) noexcept;
[[nodiscard]] ClothParticle make_cloth_particle(
    std::uint32_t x, std::uint32_t y, const ClothSettings& settings) noexcept;
[[nodiscard]] std::vector<ClothConstraint>
make_structural_cloth_constraints(const ClothSettings& settings);
[[nodiscard]] ClothParticle
integrate_cloth_particle_reference(const ClothParticle& particle,
                                   const ClothSolveSettings& settings) noexcept;
[[nodiscard]] ClothConstraintSolveResult
solve_cloth_constraint_reference(const ClothParticle& particle_a,
                                 const ClothParticle& particle_b,
                                 const ClothConstraint& constraint,
                                 float relaxation) noexcept;

} // namespace lg::compute
