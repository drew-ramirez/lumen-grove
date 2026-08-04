#include "spacetime/AccretionDisk.hpp"
#include "spacetime/BlackHoleCpuTracer.hpp"
#include "spacetime/Kerr.hpp"
#include "spacetime/Observer.hpp"
#include "spacetime/Schwarzschild.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <numbers>

namespace {

[[nodiscard]] glm::dvec3 inward_ray_for_impact(double observer_radius,
                                               double impact,
                                               double horizon_radius = 1.0)
{
    const double sine = impact / observer_radius *
                        std::sqrt(1.0 - horizon_radius / observer_radius);
    const double cosine = std::sqrt(1.0 - sine * sine);
    return {-cosine, sine, 0.0};
}

[[nodiscard]] lg::spacetime::SchwarzschildSettings orbit_test_settings()
{
    return lg::spacetime::SchwarzschildSettings{
        .horizon_radius = 1.0,
        .escape_radius = 100.0,
        .step_length = 0.001,
        .max_steps = 50000U,
    };
}

} // namespace

TEST_CASE("Schwarzschild tracer reports horizon hits", "[spacetime][blackhole]")
{
    const auto hit = lg::spacetime::trace_schwarzschild_ray(
        glm::dvec3{0.0, 0.0, -3.0},
        glm::dvec3{0.0, 0.0, 1.0},
        lg::spacetime::SchwarzschildSettings{});

    REQUIRE(hit.hit_horizon);
}

TEST_CASE("Schwarzschild radial rays have explicit terminal states",
          "[spacetime][blackhole][orbit]")
{
    const auto settings = orbit_test_settings();
    const auto inward = lg::spacetime::trace_schwarzschild_ray(
        {20.0, 0.0, 0.0}, {-1.0, 0.0, 0.0}, settings);
    const auto outward = lg::spacetime::trace_schwarzschild_ray(
        {20.0, 0.0, 0.0}, {1.0, 0.0, 0.0}, settings);

    REQUIRE(inward.status == lg::spacetime::SchwarzschildTraceStatus::captured);
    REQUIRE(outward.status == lg::spacetime::SchwarzschildTraceStatus::escaped);
}

TEST_CASE("Schwarzschild critical impact separates capture and escape",
          "[spacetime][blackhole][orbit]")
{
    constexpr double observer_radius = 100.0;
    const auto settings = orbit_test_settings();
    const auto captured = lg::spacetime::trace_schwarzschild_ray(
        {observer_radius, 0.0, 0.0},
        inward_ray_for_impact(observer_radius, 2.58),
        settings);
    const auto escaped = lg::spacetime::trace_schwarzschild_ray(
        {observer_radius, 0.0, 0.0},
        inward_ray_for_impact(observer_radius, 2.62),
        settings);

    REQUIRE(captured.status ==
            lg::spacetime::SchwarzschildTraceStatus::captured);
    REQUIRE(escaped.status == lg::spacetime::SchwarzschildTraceStatus::escaped);
}

TEST_CASE("Schwarzschild signed impact rays are mirror symmetric",
          "[spacetime][blackhole][orbit]")
{
    constexpr double observer_radius = 100.0;
    const auto settings = orbit_test_settings();
    const auto positive_direction = inward_ray_for_impact(observer_radius, 6.0);
    const auto negative_direction =
        glm::dvec3{positive_direction.x, -positive_direction.y, 0.0};
    const auto positive = lg::spacetime::trace_schwarzschild_ray(
        {observer_radius, 0.0, 0.0}, positive_direction, settings);
    const auto negative = lg::spacetime::trace_schwarzschild_ray(
        {observer_radius, 0.0, 0.0}, negative_direction, settings);

    REQUIRE(positive.status ==
            lg::spacetime::SchwarzschildTraceStatus::escaped);
    REQUIRE(negative.status ==
            lg::spacetime::SchwarzschildTraceStatus::escaped);
    REQUIRE(positive.deflection_radians ==
            Catch::Approx(negative.deflection_radians).margin(1.0e-8));
    REQUIRE(positive.escape_direction.x ==
            Catch::Approx(negative.escape_direction.x).margin(1.0e-8));
    REQUIRE(positive.escape_direction.y ==
            Catch::Approx(-negative.escape_direction.y).margin(1.0e-8));
}

TEST_CASE("Schwarzschild weak deflection agrees with asymptotic result",
          "[spacetime][blackhole][orbit]")
{
    constexpr double observer_radius = 100.0;
    constexpr double impact = 10.0;
    constexpr double weak_field =
        2.0 / impact + 15.0 * std::numbers::pi / (16.0 * impact * impact);
    const auto result = lg::spacetime::trace_schwarzschild_ray(
        {observer_radius, 0.0, 0.0},
        inward_ray_for_impact(observer_radius, impact),
        orbit_test_settings());

    REQUIRE(result.status == lg::spacetime::SchwarzschildTraceStatus::escaped);
    REQUIRE(result.deflection_radians ==
            Catch::Approx(weak_field).epsilon(0.15));
    REQUIRE(result.max_invariant_error < 1.0e-6);
}

TEST_CASE("Schwarzschild exhausted integration remains unresolved",
          "[spacetime][blackhole][orbit]")
{
    auto settings = orbit_test_settings();
    settings.max_steps = 2U;
    const auto result = lg::spacetime::trace_schwarzschild_ray(
        {100.0, 0.0, 0.0}, inward_ray_for_impact(100.0, 4.0), settings);

    REQUIRE(result.status ==
            lg::spacetime::SchwarzschildTraceStatus::unresolved);
    REQUIRE(result.steps == settings.max_steps);
}

TEST_CASE("CPU black hole reference marks center black",
          "[spacetime][blackhole]")
{
    const auto image = lg::spacetime::render_black_hole_cpu_reference(
        3U, 3U, lg::spacetime::SchwarzschildSettings{});
    REQUIRE(image.pixels.size() == 9U);
    REQUIRE(image.pixels[4].r == Catch::Approx(0.0));
    REQUIRE(image.pixels[4].g == Catch::Approx(0.0));
    REQUIRE(image.pixels[4].b == Catch::Approx(0.0));
}

TEST_CASE("Accretion disk detects annulus hits", "[spacetime][disk]")
{
    const auto hit = lg::spacetime::intersect_accretion_disk(
        glm::dvec3{3.0, 2.0, 0.0},
        glm::dvec3{0.0, -1.0, 0.0},
        lg::spacetime::AccretionDiskSettings{});

    REQUIRE(hit.has_value());
    REQUIRE(hit->radius == Catch::Approx(3.0));
    REQUIRE(lg::spacetime::accretion_disk_emission(
                *hit, lg::spacetime::AccretionDiskSettings{})
                .r > 0.0);
}

TEST_CASE(
    "Accretion disk material flow is differential and has no vertical drift",
    "[spacetime][disk][flow]")
{
    const auto frozen = lg::spacetime::accretion_disk_material_coordinates(
        {.azimuth_cycles = 0.25, .radius = 3.0, .height = 0.4},
        {.time_seconds = 12.0, .flow_speed = 0.0});
    REQUIRE(frozen.azimuth_cycles == Catch::Approx(0.25));
    REQUIRE(frozen.radius == Catch::Approx(3.0));
    REQUIRE(frozen.height == Catch::Approx(0.4));

    const auto inner = lg::spacetime::accretion_disk_material_coordinates(
        {.azimuth_cycles = 0.25, .radius = 3.0, .height = 0.4},
        {.time_seconds = 5.0, .flow_speed = 1.0});
    const auto outer = lg::spacetime::accretion_disk_material_coordinates(
        {.azimuth_cycles = 0.25, .radius = 9.0, .height = 0.4},
        {.time_seconds = 5.0, .flow_speed = 1.0});

    REQUIRE(std::abs(inner.azimuth_cycles - 0.25) >
            std::abs(outer.azimuth_cycles - 0.25));
    REQUIRE(inner.radius > 3.0);
    REQUIRE(outer.radius > 9.0);
    REQUIRE(inner.height == Catch::Approx(0.4));
    REQUIRE(outer.height == Catch::Approx(0.4));
}

TEST_CASE("Accretion disk Schwarzschild transfer is finite and directional",
          "[spacetime][disk][doppler]")
{
    const auto approaching =
        lg::spacetime::accretion_disk_frequency_shift(3.0, 1.0);
    const auto transverse =
        lg::spacetime::accretion_disk_frequency_shift(3.0, 0.0);
    const auto receding =
        lg::spacetime::accretion_disk_frequency_shift(3.0, -1.0);

    REQUIRE(std::isfinite(approaching));
    REQUIRE(approaching > transverse);
    REQUIRE(transverse > receding);
    REQUIRE(receding > 0.0);
}

TEST_CASE("Accretion disk volume noise is deterministic and periodic",
          "[spacetime][disk][noise]")
{
    const glm::dvec3 point{0.137, 0.419, 0.731};
    const double value = lg::spacetime::periodic_accretion_disk_noise(point);

    REQUIRE(value ==
            Catch::Approx(lg::spacetime::periodic_accretion_disk_noise(point)));
    REQUIRE(value == Catch::Approx(lg::spacetime::periodic_accretion_disk_noise(
                                       point + glm::dvec3{1.0, 0.0, 0.0}))
                         .margin(1.0e-12));
    REQUIRE(value == Catch::Approx(lg::spacetime::periodic_accretion_disk_noise(
                                       point + glm::dvec3{0.0, 1.0, 0.0}))
                         .margin(1.0e-12));
    REQUIRE(value == Catch::Approx(lg::spacetime::periodic_accretion_disk_noise(
                                       point + glm::dvec3{0.0, 0.0, 1.0}))
                         .margin(1.0e-12));
    REQUIRE(value >= 0.0);
    REQUIRE(value <= 1.0);
    REQUIRE(value != Catch::Approx(lg::spacetime::periodic_accretion_disk_noise(
                                       point + glm::dvec3{0.173, 0.0, 0.0}))
                         .margin(1.0e-4));
}

TEST_CASE("Observer effects stay clamped", "[spacetime][observer]")
{
    const auto shifted = lg::spacetime::apply_observer_color_shift(
        glm::dvec3{1.0},
        8.0,
        2.0,
        1.0,
        lg::spacetime::ObserverSettings{.velocity_fraction_c = 2.0});
    REQUIRE(shifted.r > 0.0);
    REQUIRE(shifted.r < 8.0);
}

TEST_CASE("Kerr spin zero matches Schwarzschild approximation",
          "[spacetime][kerr]")
{
    REQUIRE(lg::spacetime::kerr_frame_drag_offset(
                4.0, lg::spacetime::KerrSettings{.mass = 2.0, .spin = 0.0}) ==
            Catch::Approx(
                lg::spacetime::schwarzschild_equivalent_offset(4.0, 2.0)));
}
