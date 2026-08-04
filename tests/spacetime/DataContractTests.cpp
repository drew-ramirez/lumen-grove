#include "spacetime/GeodesicLut.hpp"
#include "spacetime/NBody.hpp"
#include "spacetime/Schwarzschild.hpp"
#include "spacetime/SpacetimeDebug.hpp"
#include "spacetime/StarfieldCubemap.hpp"
#include "spacetime/TovSolver.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <glm/geometric.hpp>

#include <cmath>
#include <filesystem>

namespace {

[[nodiscard]] std::filesystem::path temp_file(const char* name)
{
    return std::filesystem::temp_directory_path() / name;
}

} // namespace

TEST_CASE("Geodesic LUT metadata validates range and version",
          "[spacetime][lut]")
{
    const lg::spacetime::GeodesicLutMetadata metadata{
        .impact_samples = 4U,
        .distance_samples = 3U,
        .min_impact = 0.0,
        .max_impact = 8.0,
        .min_distance = 4.0,
        .max_distance = 32.0,
        .integration_step = 0.004,
        .max_steps = 12000U,
    };
    const auto lut = lg::spacetime::bake_schwarzschild_geodesic_lut(metadata);
    REQUIRE(lut.entries.size() == 12U);

    auto bad = metadata;
    bad.version = 99U;
    REQUIRE_FALSE(lg::spacetime::validate_geodesic_lut_metadata(bad).empty());
}

TEST_CASE("Schwarzschild geodesic LUT v3 is deterministic and solver backed",
          "[spacetime][lut]")
{
    const lg::spacetime::GeodesicLutMetadata metadata{
        .impact_samples = 13U,
        .distance_samples = 3U,
        .min_impact = 0.0,
        .max_impact = 12.0,
        .min_distance = 24.0,
        .max_distance = 48.0,
        .integration_step = 0.002,
        .max_steps = 20000U,
    };
    const auto first = lg::spacetime::bake_schwarzschild_geodesic_lut(metadata);
    const auto second =
        lg::spacetime::bake_schwarzschild_geodesic_lut(metadata);

    REQUIRE(first.metadata.version == 3U);
    REQUIRE(first.entries == second.entries);
    REQUIRE(first.entries.size() == 39U);
    const auto center = lg::spacetime::geodesic_lut_entry(first, 0U, 0U);
    const auto near_critical = lg::spacetime::geodesic_lut_entry(first, 3U, 0U);
    const auto wide = lg::spacetime::geodesic_lut_entry(first, 12U, 2U);

    REQUIRE(center.capture > 0.5F);
    REQUIRE(wide.capture < 0.5F);
    REQUIRE(near_critical.deflection_radians > wide.deflection_radians);
    REQUIRE(near_critical.closest_approach >= 1.0F);

    for (const auto& entry : first.entries) {
        REQUIRE(lg::spacetime::geodesic_lut_entry_is_finite(entry));
        REQUIRE(entry.capture >= 0.0F);
        REQUIRE(entry.capture <= 1.0F);
        REQUIRE(entry.unresolved >= 0.0F);
        REQUIRE(entry.unresolved <= 1.0F);
        REQUIRE(entry.invariant_error >= 0.0F);
    }
}

TEST_CASE("Schwarzschild geodesic LUT agrees with direct solver",
          "[spacetime][lut]")
{
    const lg::spacetime::GeodesicLutMetadata metadata{
        .impact_samples = 11U,
        .distance_samples = 2U,
        .min_impact = 2.0,
        .max_impact = 12.0,
        .min_distance = 32.0,
        .max_distance = 48.0,
        .integration_step = 0.002,
        .max_steps = 20000U,
    };
    const auto lut = lg::spacetime::bake_schwarzschild_geodesic_lut(metadata);

    for (const std::uint32_t impact_index : {1U, 4U, 8U, 10U}) {
        const double impact =
            metadata.min_impact +
            static_cast<double>(impact_index) /
                static_cast<double>(metadata.impact_samples - 1U) *
                (metadata.max_impact - metadata.min_impact);
        const double observer = metadata.min_distance;
        const double sine = impact / observer * std::sqrt(1.0 - 1.0 / observer);
        const auto direct = lg::spacetime::trace_schwarzschild_ray(
            {observer, 0.0, 0.0},
            {-std::sqrt(1.0 - sine * sine), sine, 0.0},
            lg::spacetime::SchwarzschildSettings{
                .horizon_radius = 1.0,
                .escape_radius = observer,
                .step_length = metadata.integration_step,
                .max_steps = metadata.max_steps,
            });
        const auto& entry =
            lg::spacetime::geodesic_lut_entry(lut, impact_index, 0U);

        REQUIRE(entry.unresolved < 0.5F);
        REQUIRE(entry.deflection_radians ==
                Catch::Approx(direct.deflection_radians).margin(0.02));
    }
}

TEST_CASE("Geodesic LUT writes and reloads metadata", "[spacetime][lut]")
{
    const auto path = temp_file("lumen_grove_geodesic_lut_test.txt");
    const auto lut = lg::spacetime::bake_schwarzschild_geodesic_lut(
        lg::spacetime::GeodesicLutMetadata{
            .impact_samples = 2U,
            .distance_samples = 2U,
            .min_impact = 0.0,
            .max_impact = 4.0,
            .min_distance = 8.0,
            .max_distance = 16.0,
            .integration_step = 0.004,
            .max_steps = 12000U,
        });
    lg::spacetime::write_geodesic_lut(lut, path);
    const auto loaded = lg::spacetime::read_geodesic_lut(path);
    std::filesystem::remove(path);

    REQUIRE(loaded.metadata.impact_samples == 2U);
    REQUIRE(loaded.entries.size() == 4U);
    REQUIRE(loaded.entries.front().closest_approach >= 1.0F);
}

TEST_CASE("Generated starfield cubemap is deterministic HDR data",
          "[spacetime][sky]")
{
    const lg::spacetime::StarfieldCubemapMetadata metadata{
        .face_size = 8U,
        .seed = 17U,
        .exposure = 1.25F,
    };
    const auto a = lg::spacetime::bake_starfield_cubemap(metadata);
    const auto b = lg::spacetime::bake_starfield_cubemap(metadata);

    REQUIRE(lg::spacetime::validate_starfield_cubemap(a).empty());
    REQUIRE(a.pixels.size() == 8U * 8U * 6U);
    REQUIRE(a.pixels == b.pixels);
    REQUIRE(lg::spacetime::starfield_cubemap_max_luminance(a) > 1.0F);

    const auto path = temp_file("lumen_grove_starfield_cubemap_test.txt");
    lg::spacetime::write_starfield_cubemap(a, path);
    const auto loaded = lg::spacetime::read_starfield_cubemap(path);
    std::filesystem::remove(path);

    REQUIRE(loaded.metadata.face_size == metadata.face_size);
    REQUIRE(loaded.pixels == a.pixels);
}

TEST_CASE("N-body presets step deterministically and bound trails",
          "[spacetime][nbody]")
{
    auto a = lg::spacetime::make_nbody_preset("binary");
    auto b = lg::spacetime::make_nbody_preset("binary");
    const lg::spacetime::NBodySettings settings{
        .time_step = 0.01,
        .max_trail_points = 2U,
    };
    lg::spacetime::step_nbody(a, settings);
    lg::spacetime::step_nbody(b, settings);

    REQUIRE(a.bodies.front().position.x == b.bodies.front().position.x);
    REQUIRE(a.trail_points.size() == 2U);
    lg::spacetime::reset_nbody_trails(a);
    REQUIRE(a.trail_points.empty());
}

TEST_CASE("Figure-eight N-body preset conserves barycentric invariants",
          "[spacetime][nbody]")
{
    auto state = lg::spacetime::make_nbody_preset("figure-eight");
    const auto initial = lg::spacetime::nbody_diagnostics(state, 0.0001);
    const lg::spacetime::NBodySettings settings{
        .time_step = 1.0 / 480.0,
        .softening = 0.0001,
        .max_trail_points = 4096U,
    };
    for (int step = 0; step < 3000; ++step) {
        lg::spacetime::step_nbody(state, settings);
    }
    const auto final =
        lg::spacetime::nbody_diagnostics(state, settings.softening);

    REQUIRE(state.bodies.size() == 3U);
    REQUIRE(glm::length(final.center_of_mass) < 1.0e-9);
    REQUIRE(glm::length(final.linear_momentum) < 1.0e-9);
    REQUIRE(std::abs((final.total_energy - initial.total_energy) /
                     initial.total_energy) < 5.0e-4);
}

TEST_CASE("TOV solver produces monotonic exportable profiles",
          "[spacetime][tov]")
{
    const auto profile =
        lg::spacetime::solve_tov_profile(lg::spacetime::TovSettings{});
    REQUIRE(profile.status == lg::spacetime::TovSolveStatus::converged);
    REQUIRE(profile.surface_radius > 0.0);
    REQUIRE(profile.gravitational_mass > 0.0);
    REQUIRE(profile.compactness > 0.0);
    REQUIRE(profile.compactness < 0.5);
    REQUIRE(lg::spacetime::tov_profile_is_monotonic(profile));

    const auto path = temp_file("lumen_grove_tov_profile_test.txt");
    lg::spacetime::write_tov_profile(profile, path);
    const auto loaded = lg::spacetime::read_tov_profile(path);
    std::filesystem::remove(path);

    REQUIRE(lg::spacetime::tov_profile_is_monotonic(loaded));
}

TEST_CASE("Spacetime trace export writes CSV", "[spacetime][debug]")
{
    const auto path = temp_file("lumen_grove_spacetime_trace_test.csv");
    lg::spacetime::write_trace_csv(
        lg::spacetime::SpacetimeTrace{
            .points = {{.position = {1.0, 2.0, 3.0}, .parameter = 0.5}},
        },
        path);
    REQUIRE(std::filesystem::is_regular_file(path));
    std::filesystem::remove(path);
}
