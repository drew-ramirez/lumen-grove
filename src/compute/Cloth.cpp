#include "compute/Cloth.hpp"

#include <algorithm>
#include <cmath>

#include <glm/geometric.hpp>

namespace lg::compute {

ClothSettings clamp_cloth_settings(ClothSettings settings) noexcept
{
    settings.columns = std::clamp(settings.columns, 2U, 256U);
    settings.rows = std::clamp(settings.rows, 2U, 256U);
    settings.spacing = std::clamp(settings.spacing, 0.001F, 4.0F);
    settings.stiffness = std::clamp(settings.stiffness, 0.0F, 1.0F);
    return settings;
}

ClothSolveSettings
clamp_cloth_solve_settings(ClothSolveSettings settings) noexcept
{
    settings.dt = std::clamp(settings.dt, 1.0F / 240.0F, 1.0F / 15.0F);
    settings.damping = std::clamp(settings.damping, 0.0F, 1.0F);
    settings.iterations = std::clamp(settings.iterations, 1U, 32U);
    return settings;
}

ClothRenderSettings
clamp_cloth_render_settings(ClothRenderSettings settings) noexcept
{
    settings.world_scale = std::clamp(settings.world_scale, 0.1F, 128.0F);
    settings.point_size = std::clamp(settings.point_size, 1.0F, 32.0F);
    return settings;
}

ClothGridDesc make_cloth_grid_desc(const ClothSettings& settings) noexcept
{
    const auto clamped = clamp_cloth_settings(settings);
    const auto particle_count = clamped.columns * clamped.rows;
    const auto horizontal = clamped.rows * (clamped.columns - 1U);
    const auto vertical = clamped.columns * (clamped.rows - 1U);
    const auto constraint_count = horizontal + vertical;
    return ClothGridDesc{
        .columns = clamped.columns,
        .rows = clamped.rows,
        .particle_count = particle_count,
        .structural_constraint_count = constraint_count,
        .particle_buffer =
            make_storage_buffer_desc(sizeof(ClothParticle), particle_count),
        .constraint_buffer =
            make_storage_buffer_desc(sizeof(ClothConstraint), constraint_count),
    };
}

ClothRenderStats
make_cloth_render_stats(const ClothSettings& settings,
                        const ClothRenderSettings& render_settings) noexcept
{
    const auto grid = make_cloth_grid_desc(settings);
    const auto render = clamp_cloth_render_settings(render_settings);
    return ClothRenderStats{
        .particle_count = grid.particle_count,
        .structural_line_index_count = grid.structural_constraint_count * 2U,
        .point_vertex_count = grid.particle_count,
        .world_scale = render.world_scale,
        .render_enabled = render.enabled,
    };
}

ClothSolveStats
make_cloth_solve_stats(const ClothSettings& settings,
                       const ClothSolveSettings& solve_settings) noexcept
{
    const auto grid = make_cloth_grid_desc(settings);
    const auto solve = clamp_cloth_solve_settings(solve_settings);
    constexpr WorkgroupSize local_size{64U, 1U, 1U};
    return ClothSolveStats{
        .particle_count = grid.particle_count,
        .constraint_count = grid.structural_constraint_count,
        .integrate_groups = make_dispatch_groups(
            DispatchExtent{grid.particle_count, 1U, 1U}, local_size),
        .constraint_groups = make_dispatch_groups(
            DispatchExtent{grid.structural_constraint_count, 1U, 1U},
            local_size),
        .iterations = solve.iterations,
    };
}

std::uint32_t cloth_particle_index(std::uint32_t x,
                                   std::uint32_t y,
                                   const ClothSettings& settings) noexcept
{
    const auto clamped = clamp_cloth_settings(settings);
    const auto clamped_x = std::min(x, clamped.columns - 1U);
    const auto clamped_y = std::min(y, clamped.rows - 1U);
    return clamped_y * clamped.columns + clamped_x;
}

ClothParticle make_cloth_particle(std::uint32_t x,
                                  std::uint32_t y,
                                  const ClothSettings& settings) noexcept
{
    const auto clamped = clamp_cloth_settings(settings);
    const auto clamped_x = std::min(x, clamped.columns - 1U);
    const auto clamped_y = std::min(y, clamped.rows - 1U);
    const auto position =
        clamped.origin +
        glm::vec3{static_cast<float>(clamped_x) * clamped.spacing,
                  -static_cast<float>(clamped_y) * clamped.spacing,
                  0.0F};
    const bool top_left = clamped_x == 0U && clamped_y == 0U;
    const bool top_right = clamped_x == clamped.columns - 1U && clamped_y == 0U;
    const float pinned =
        clamped.pin_top_corners && (top_left || top_right) ? 1.0F : 0.0F;
    return ClothParticle{
        .position_mass = {position.x, position.y, position.z, 1.0F},
        .previous_position_pin = {position.x, position.y, position.z, pinned},
    };
}

std::vector<ClothConstraint>
make_structural_cloth_constraints(const ClothSettings& settings)
{
    const auto clamped = clamp_cloth_settings(settings);
    std::vector<ClothConstraint> constraints{};
    constraints.reserve(
        make_cloth_grid_desc(clamped).structural_constraint_count);

    for (std::uint32_t y = 0; y < clamped.rows; ++y) {
        for (std::uint32_t x = 0; x + 1U < clamped.columns; ++x) {
            constraints.push_back(ClothConstraint{
                .particle_a = cloth_particle_index(x, y, clamped),
                .particle_b = cloth_particle_index(x + 1U, y, clamped),
                .rest_length = clamped.spacing,
                .stiffness = clamped.stiffness,
            });
        }
    }
    for (std::uint32_t y = 0; y + 1U < clamped.rows; ++y) {
        for (std::uint32_t x = 0; x < clamped.columns; ++x) {
            constraints.push_back(ClothConstraint{
                .particle_a = cloth_particle_index(x, y, clamped),
                .particle_b = cloth_particle_index(x, y + 1U, clamped),
                .rest_length = clamped.spacing,
                .stiffness = clamped.stiffness,
            });
        }
    }
    return constraints;
}

ClothParticle
integrate_cloth_particle_reference(const ClothParticle& particle,
                                   const ClothSolveSettings& settings) noexcept
{
    const auto solve = clamp_cloth_solve_settings(settings);
    if (particle.previous_position_pin.w > 0.5F) {
        return particle;
    }

    auto next = particle;
    const glm::vec3 position{particle.position_mass.x,
                             particle.position_mass.y,
                             particle.position_mass.z};
    const glm::vec3 previous{particle.previous_position_pin.x,
                             particle.previous_position_pin.y,
                             particle.previous_position_pin.z};
    const auto velocity = (position - previous) * solve.damping;
    const auto integrated =
        position + velocity + solve.gravity * solve.dt * solve.dt;
    next.previous_position_pin = {
        position.x, position.y, position.z, particle.previous_position_pin.w};
    next.position_mass = {
        integrated.x, integrated.y, integrated.z, particle.position_mass.w};
    return next;
}

ClothConstraintSolveResult
solve_cloth_constraint_reference(const ClothParticle& particle_a,
                                 const ClothParticle& particle_b,
                                 const ClothConstraint& constraint,
                                 float relaxation) noexcept
{
    auto next_a = particle_a;
    auto next_b = particle_b;
    const glm::vec3 position_a{particle_a.position_mass.x,
                               particle_a.position_mass.y,
                               particle_a.position_mass.z};
    const glm::vec3 position_b{particle_b.position_mass.x,
                               particle_b.position_mass.y,
                               particle_b.position_mass.z};
    const auto delta = position_b - position_a;
    const float distance = std::max(glm::length(delta), 0.000001F);
    const float error = distance - std::max(constraint.rest_length, 0.0F);
    const auto correction =
        delta * (error / distance) *
        std::clamp(constraint.stiffness * relaxation, 0.0F, 1.0F);
    const bool pin_a = particle_a.previous_position_pin.w > 0.5F;
    const bool pin_b = particle_b.previous_position_pin.w > 0.5F;

    glm::vec3 solved_a = position_a;
    glm::vec3 solved_b = position_b;
    if (!pin_a && !pin_b) {
        solved_a += correction * 0.5F;
        solved_b -= correction * 0.5F;
    } else if (pin_a && !pin_b) {
        solved_b -= correction;
    } else if (!pin_a && pin_b) {
        solved_a += correction;
    }

    next_a.position_mass = {
        solved_a.x, solved_a.y, solved_a.z, particle_a.position_mass.w};
    next_b.position_mass = {
        solved_b.x, solved_b.y, solved_b.z, particle_b.position_mass.w};
    return ClothConstraintSolveResult{
        .particle_a = next_a,
        .particle_b = next_b,
        .error_before = error,
        .moved = !pin_a || !pin_b,
    };
}

} // namespace lg::compute
