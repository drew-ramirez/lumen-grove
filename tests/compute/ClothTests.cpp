#include "compute/Cloth.hpp"
#include "vk/ShaderInterface.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <filesystem>
#include <type_traits>

TEST_CASE("Cloth settings clamp to solver-safe grid ranges", "[compute][cloth]")
{
    const auto settings =
        lg::compute::clamp_cloth_settings(lg::compute::ClothSettings{
            .columns = 0U,
            .rows = 999U,
            .spacing = 0.0F,
            .stiffness = 3.0F,
        });

    REQUIRE(settings.columns == 2U);
    REQUIRE(settings.rows == 256U);
    REQUIRE(settings.spacing == Catch::Approx(0.001F));
    REQUIRE(settings.stiffness == Catch::Approx(1.0F));
}

TEST_CASE("Cloth GPU layouts are std430-friendly", "[compute][cloth]")
{
    STATIC_REQUIRE(std::is_standard_layout_v<lg::compute::ClothParticle>);
    STATIC_REQUIRE(sizeof(lg::compute::ClothParticle) == 32);
    STATIC_REQUIRE(offsetof(lg::compute::ClothParticle, position_mass) == 0);
    STATIC_REQUIRE(
        offsetof(lg::compute::ClothParticle, previous_position_pin) == 16);

    STATIC_REQUIRE(std::is_standard_layout_v<lg::compute::ClothConstraint>);
    STATIC_REQUIRE(sizeof(lg::compute::ClothConstraint) == 16);

    const auto desc = lg::compute::make_cloth_grid_desc(
        lg::compute::ClothSettings{.columns = 4U, .rows = 3U});
    REQUIRE(desc.particle_count == 12U);
    REQUIRE(desc.structural_constraint_count == 17U);
    REQUIRE(desc.particle_buffer.element_size ==
            sizeof(lg::compute::ClothParticle));
    REQUIRE(desc.constraint_buffer.element_size ==
            sizeof(lg::compute::ClothConstraint));
}

TEST_CASE("Cloth grid builds pinned top corners and structural constraints",
          "[compute][cloth][cloth-data]")
{
    const lg::compute::ClothSettings settings{
        .columns = 3U,
        .rows = 2U,
        .spacing = 0.5F,
        .origin = {1.0F, 2.0F, 0.0F},
    };

    const auto top_left = lg::compute::make_cloth_particle(0U, 0U, settings);
    const auto top_right = lg::compute::make_cloth_particle(2U, 0U, settings);
    const auto lower = lg::compute::make_cloth_particle(1U, 1U, settings);
    const auto constraints =
        lg::compute::make_structural_cloth_constraints(settings);

    REQUIRE(top_left.previous_position_pin.w == Catch::Approx(1.0F));
    REQUIRE(top_right.previous_position_pin.w == Catch::Approx(1.0F));
    REQUIRE(lower.previous_position_pin.w == Catch::Approx(0.0F));
    REQUIRE(lower.position_mass.x == Catch::Approx(1.5F));
    REQUIRE(lower.position_mass.y == Catch::Approx(1.5F));
    REQUIRE(constraints.size() == 7U);
    REQUIRE(constraints.front().particle_a == 0U);
    REQUIRE(constraints.front().particle_b == 1U);
    REQUIRE(constraints.front().rest_length == Catch::Approx(0.5F));
}

TEST_CASE(
    "Cloth reference integration preserves pins and integrates free particles",
    "[compute][cloth][cloth-compute]")
{
    const auto pinned =
        lg::compute::make_cloth_particle(0U, 0U, lg::compute::ClothSettings{});
    auto free = lg::compute::make_cloth_particle(
        1U, 1U, lg::compute::ClothSettings{.pin_top_corners = false});
    free.previous_position_pin.x -= 0.1F;

    const auto pinned_result = lg::compute::integrate_cloth_particle_reference(
        pinned, lg::compute::ClothSolveSettings{});
    const auto free_result = lg::compute::integrate_cloth_particle_reference(
        free,
        lg::compute::ClothSolveSettings{
            .dt = 1.0F / 60.0F,
            .damping = 1.0F,
            .gravity = {0.0F, -9.0F, 0.0F},
        });

    REQUIRE(pinned_result.position_mass.x ==
            Catch::Approx(pinned.position_mass.x));
    REQUIRE(free_result.position_mass.x > free.position_mass.x);
    REQUIRE(free_result.position_mass.y < free.position_mass.y);
}

TEST_CASE("Cloth reference constraint respects pinned endpoints",
          "[compute][cloth][cloth-compute]")
{
    const lg::compute::ClothParticle pinned{
        .position_mass = {0.0F, 0.0F, 0.0F, 1.0F},
        .previous_position_pin = {0.0F, 0.0F, 0.0F, 1.0F},
    };
    const lg::compute::ClothParticle free{
        .position_mass = {2.0F, 0.0F, 0.0F, 1.0F},
        .previous_position_pin = {2.0F, 0.0F, 0.0F, 0.0F},
    };

    const auto result = lg::compute::solve_cloth_constraint_reference(
        pinned,
        free,
        lg::compute::ClothConstraint{
            .particle_a = 0U,
            .particle_b = 1U,
            .rest_length = 1.0F,
            .stiffness = 1.0F,
        },
        1.0F);

    REQUIRE(result.error_before == Catch::Approx(1.0F));
    REQUIRE(result.particle_a.position_mass.x == Catch::Approx(0.0F));
    REQUIRE(result.particle_b.position_mass.x == Catch::Approx(1.0F));
    REQUIRE(result.moved);
}

TEST_CASE("Cloth compute shaders match particle and constraint interfaces",
          "[compute][cloth][cloth-compute][shader-interface]")
{
    const auto shader_root = std::filesystem::path{LG_SOURCE_DIR} / "shaders";
    const std::array integrate_sources{shader_root /
                                       "compute/cloth_integrate.comp"};
    const std::array constraint_sources{shader_root /
                                        "compute/cloth_constraints.comp"};

    REQUIRE(lg::vk::validate_shader_sources(
                lg::vk::make_cloth_integrate_shader_spec(),
                integrate_sources,
                shader_root)
                .empty());
    REQUIRE(lg::vk::validate_shader_sources(
                lg::vk::make_cloth_constraints_shader_spec(),
                constraint_sources,
                shader_root)
                .empty());
}

TEST_CASE("Cloth render stats describe point and wire workloads",
          "[compute][cloth][cloth-render]")
{
    const auto stats = lg::compute::make_cloth_render_stats(
        lg::compute::ClothSettings{.columns = 8U, .rows = 4U},
        lg::compute::ClothRenderSettings{.world_scale = 5.0F});

    REQUIRE(stats.particle_count == 32U);
    REQUIRE(stats.point_vertex_count == 32U);
    REQUIRE(stats.structural_line_index_count == 104U);
    REQUIRE(stats.world_scale == Catch::Approx(5.0F));
    REQUIRE(stats.render_enabled);
}

TEST_CASE("Cloth point shader matches render interface",
          "[compute][cloth][cloth-render][shader-interface]")
{
    const auto shader_root = std::filesystem::path{LG_SOURCE_DIR} / "shaders";
    const std::array sources{shader_root / "raster/cloth_points.vert",
                             shader_root / "raster/cloth_points.frag"};
    const auto diagnostics = lg::vk::validate_shader_sources(
        lg::vk::make_cloth_points_shader_spec(), sources, shader_root);

    REQUIRE(diagnostics.empty());
}
