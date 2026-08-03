#include "spacetime/LensingToy.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

TEST_CASE("Toy lensing clamps settings and bends rays", "[spacetime][lensing]")
{
    const auto settings = lg::spacetime::clamp_lensing_toy_settings(
        lg::spacetime::LensingToySettings{
            .mass = -1.0,
            .softening_radius = 0.0,
            .steps = 0U,
            .step_length = 0.0,
        });
    REQUIRE(settings.mass >= 0.0);
    REQUIRE(settings.softening_radius > 0.0);
    REQUIRE(settings.steps >= 1U);
    REQUIRE(settings.step_length > 0.0);

    const auto result = lg::spacetime::bend_lensing_toy_ray(
        glm::dvec3{1.5, 0.0, -4.0},
        glm::dvec3{0.0, 0.0, 1.0},
        lg::spacetime::LensingToySettings{});
    REQUIRE(result.accumulated_bend > 0.0);
    REQUIRE(result.steps == 64U);
}

TEST_CASE("Thin lens is identity at zero mass", "[spacetime][lensing]")
{
    const glm::dvec2 image{0.37, -0.21};
    const auto source = lg::spacetime::map_thin_lens_image(
        image, lg::spacetime::ThinLensSettings{.einstein_radius = 0.0});

    REQUIRE(source.x == Catch::Approx(image.x));
    REQUIRE(source.y == Catch::Approx(image.y));
}

TEST_CASE("Aligned thin lens maps Einstein radius to the source",
          "[spacetime][lensing]")
{
    const lg::spacetime::ThinLensSettings settings{
        .einstein_radius = 0.24,
        .softening_radius = 1.0e-6,
        .external_shear = 0.0,
    };
    const auto source = lg::spacetime::map_thin_lens_image(
        glm::dvec2{settings.einstein_radius, 0.0}, settings);

    REQUIRE(glm::length(source) == Catch::Approx(0.0).margin(1.0e-5));
}

TEST_CASE("Thin lens source animation is deterministic and periodic",
          "[spacetime][lensing]")
{
    const lg::spacetime::ThinLensSettings settings{
        .source_offset = {0.08, -0.02},
        .source_orbit_radius = 0.12,
        .source_orbit_period = 10.0,
    };
    const auto start = lg::spacetime::animated_lensing_source(settings, 0.0);
    const auto repeated =
        lg::spacetime::animated_lensing_source(settings, 10.0);

    REQUIRE(start.x == Catch::Approx(repeated.x).margin(1.0e-9));
    REQUIRE(start.y == Catch::Approx(repeated.y).margin(1.0e-9));
}
