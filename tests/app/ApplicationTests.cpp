#include "app/Application.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>

TEST_CASE("Application arguments support smoke and validation controls",
          "[app]")
{
    const std::array args{
        "lumen_grove",
        "--smoke",
        "--frames",
        "4",
        "--shadow-resolution",
        "2048",
        "--no-validation",
    };

    const auto config = lg::parse_arguments(args);

    REQUIRE(config.smoke);
    REQUIRE(config.max_frames.has_value());
    REQUIRE(*config.max_frames == 4);
    REQUIRE_FALSE(config.validation_enabled);
    REQUIRE(config.shadow_resolution == 2048);
}

TEST_CASE("Smoke run does not require a window or Vulkan device",
          "[app][smoke]")
{
    lg::Application app{lg::ApplicationConfig{.smoke = true}};

    REQUIRE(app.run() == 0);
}
