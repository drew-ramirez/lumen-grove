#include "app/Application.hpp"

#include "assets/AssetPaths.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <stdexcept>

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
        "--gltf",
        "assets/models/gltf/boombox/BoomBox.gltf",
        "--spacetime",
        "blackhole",
        "--no-validation",
    };

    const auto config = lg::parse_arguments(args);

    REQUIRE(config.smoke);
    REQUIRE(config.max_frames.has_value());
    REQUIRE(*config.max_frames == 4);
    REQUIRE_FALSE(config.validation_enabled);
    REQUIRE(config.shadow_resolution == 2048);
    REQUIRE(config.gltf_scene_path.has_value());
    REQUIRE(*config.gltf_scene_path ==
            "assets/models/gltf/boombox/BoomBox.gltf");
    REQUIRE_FALSE(config.particle_overlay_enabled);
    REQUIRE(config.spacetime_mode ==
            lg::spacetime::SpacetimeDemoMode::blackhole);
}

TEST_CASE("Smoke run does not require a window or Vulkan device",
          "[app][smoke]")
{
    lg::Application app{lg::ApplicationConfig{.smoke = true}};

    REQUIRE(app.run() == 0);
}

TEST_CASE("Smoke run parses an optional glTF scene without Vulkan",
          "[app][smoke][gltf]")
{
    lg::Application app{lg::ApplicationConfig{
        .smoke = true,
        .gltf_scene_path =
            lg::assets::asset_path("models/gltf/boombox/BoomBox.gltf"),
    }};

    REQUIRE(app.run() == 0);
}

TEST_CASE("Application arguments default spacetime to none", "[app][spacetime]")
{
    const std::array args{"lumen_grove"};

    const auto config = lg::parse_arguments(args);

    REQUIRE(config.spacetime_mode == lg::spacetime::SpacetimeDemoMode::none);
    REQUIRE(config.particle_overlay_enabled);
}

TEST_CASE("Application arguments reject invalid spacetime modes",
          "[app][spacetime]")
{
    const std::array args{"lumen_grove", "--spacetime", "warp"};

    REQUIRE_THROWS_AS(lg::parse_arguments(args), std::invalid_argument);
}

TEST_CASE("Application arguments reject removed showcase mode",
          "[app][spacetime]")
{
    const std::array args{"lumen_grove", "--spacetime", "showcase"};

    REQUIRE_THROWS_AS(lg::parse_arguments(args), std::invalid_argument);
}
