#include "app/Time.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <limits>

TEST_CASE("FrameTimer returns monotonic frame metadata", "[app][time]")
{
    lg::FrameTimer timer{};

    const auto first = timer.tick();
    const auto second = timer.tick();

    REQUIRE(first.delta_seconds >= 0.0);
    REQUIRE(second.delta_seconds >= 0.0);
    REQUIRE(second.elapsed_seconds >= first.elapsed_seconds);
    REQUIRE(first.frame_index == 0);
    REQUIRE(second.frame_index == 1);
}

TEST_CASE("Fixed simulation time is independent of render intervals",
          "[app][time]")
{
    constexpr double tick = lg::FixedStepClock::timestep_seconds;
    lg::FixedStepClock clock{};
    const auto first = clock.advance(0.25 * tick);
    REQUIRE(first.steps == 0);
    REQUIRE(first.interpolation_alpha == Catch::Approx(0.25));
    REQUIRE(first.elapsed_seconds == 0.0);

    const auto second = clock.advance(0.75 * tick);
    REQUIRE(second.steps == 1);
    REQUIRE(second.interpolation_alpha == 0.0);
    REQUIRE(second.elapsed_seconds == 0.0);

    const auto third = clock.advance(2.5 * tick);
    REQUIRE(third.steps == 2);
    REQUIRE(third.interpolation_alpha == Catch::Approx(0.5));
    REQUIRE(third.elapsed_seconds == Catch::Approx(2.5 * tick));

    lg::FixedStepClock same_time{};
    const auto equivalent = same_time.advance(3.5 * tick);
    REQUIRE(equivalent.steps == second.steps + third.steps);
    REQUIRE(equivalent.interpolation_alpha ==
            Catch::Approx(third.interpolation_alpha));
    REQUIRE(equivalent.elapsed_seconds == Catch::Approx(third.elapsed_seconds));
}

TEST_CASE(
    "Fixed simulation discards excess catch-up and keeps the fractional tick",
    "[app][time]")
{
    constexpr double tick = lg::FixedStepClock::timestep_seconds;
    lg::FixedStepClock clock{};
    REQUIRE(clock.advance(0.25 * tick).steps == 0);

    const auto stalled = clock.advance(5.127);
    REQUIRE(stalled.steps == lg::FixedStepClock::max_steps_per_frame);
    REQUIRE(stalled.interpolation_alpha == Catch::Approx(0.25));
    REQUIRE(stalled.elapsed_seconds == Catch::Approx(7.25 * tick));

    REQUIRE(clock.advance(0.0).steps == 0);
    const auto resumed = clock.advance(0.75 * tick);
    REQUIRE(resumed.steps == 1);
    REQUIRE(resumed.interpolation_alpha == 0.0);
    REQUIRE(resumed.elapsed_seconds == Catch::Approx(8.0 * tick));
}

TEST_CASE("Invalid frame intervals do not corrupt fixed simulation time",
          "[app][time]")
{
    constexpr double tick = lg::FixedStepClock::timestep_seconds;
    lg::FixedStepClock clock{};
    REQUIRE(clock.advance(0.5 * tick).steps == 0);
    REQUIRE(clock.advance(-0.5).steps == 0);
    REQUIRE(clock.advance(std::numeric_limits<double>::quiet_NaN()).steps == 0);
    REQUIRE(clock.advance(std::numeric_limits<double>::infinity()).steps == 0);
    REQUIRE(clock.advance(0.5 * tick).steps == 1);
}
