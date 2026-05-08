#include "app/Time.hpp"

#include <catch2/catch_test_macros.hpp>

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
