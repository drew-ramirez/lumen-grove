#include "compute/Cloth.hpp"

#include <algorithm>
#include <cmath>

namespace lg::compute {

ClothSettings clamp_cloth_settings(ClothSettings settings) noexcept
{
    settings.columns = std::clamp(settings.columns, 2U, 256U);
    settings.rows = std::clamp(settings.rows, 2U, 256U);
    settings.spacing = std::clamp(settings.spacing, 0.001F, 4.0F);
    settings.stiffness = std::clamp(settings.stiffness, 0.0F, 1.0F);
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

} // namespace lg::compute
