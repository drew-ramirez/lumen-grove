#include "render/ShadowConfig.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Shadow resolution is clamped to renderer-supported range",
          "[render][shadow]")
{
    REQUIRE(lg::render::clamp_shadow_resolution(64) ==
            lg::render::min_shadow_resolution);
    REQUIRE(lg::render::clamp_shadow_resolution(2048) == 2048);
    REQUIRE(lg::render::clamp_shadow_resolution(8192) ==
            lg::render::max_shadow_resolution);
}
