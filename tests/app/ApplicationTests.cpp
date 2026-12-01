#include "app/Application.hpp"

#include "assets/AssetPaths.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <filesystem>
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
}

TEST_CASE("Application arguments enable advanced Vulkan validation", "[app]")
{
    const std::array args{
        "lumen_grove",
        "--no-validation",
        "--sync-validation",
        "--gpu-assisted-validation",
        "--check-memory-leaks",
    };

    const auto config = lg::parse_arguments(args);

    REQUIRE(config.validation_enabled);
    REQUIRE(config.validation_options.synchronization);
    REQUIRE(config.validation_options.gpu_assisted);
    REQUIRE(config.validation_options.check_memory_leaks);
}

TEST_CASE("Application arguments accept an authored scene path", "[app][scene]")
{
    const std::array args{
        "lumen_grove",
        "--scene",
        "data/scenes/authored scene.lgscene.json",
    };
    const auto config = lg::parse_arguments(args);

    REQUIRE(config.scene_path ==
            std::filesystem::path{"data/scenes/authored scene.lgscene.json"});
    REQUIRE_FALSE(config.gltf_scene_path.has_value());
}

TEST_CASE("Application arguments reject missing and conflicting scene paths",
          "[app][scene]")
{
    const std::array missing_path{"lumen_grove", "--scene"};
    const std::array option_instead_of_path{
        "lumen_grove", "--scene", "--smoke"};
    const std::array conflicting_paths{
        "lumen_grove", "--scene", "level.lgscene.json", "--gltf", "mesh.glb"};

    REQUIRE_THROWS_AS(lg::parse_arguments(missing_path), std::invalid_argument);
    REQUIRE_THROWS_AS(lg::parse_arguments(option_instead_of_path),
                      std::invalid_argument);
    REQUIRE_THROWS_AS(lg::parse_arguments(conflicting_paths),
                      std::invalid_argument);
}

TEST_CASE("Disabling Vulkan validation clears both layer modes", "[app]")
{
    const std::array args{
        "lumen_grove",
        "--sync-validation",
        "--gpu-assisted-validation",
        "--check-memory-leaks",
        "--no-validation",
    };

    const auto config = lg::parse_arguments(args);

    REQUIRE_FALSE(config.validation_enabled);
    REQUIRE_FALSE(config.validation_options.synchronization);
    REQUIRE_FALSE(config.validation_options.gpu_assisted);
    REQUIRE(config.validation_options.check_memory_leaks);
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

TEST_CASE("Smoke run validates an authored scene without Vulkan",
          "[app][smoke][scene]")
{
    lg::Application app{lg::ApplicationConfig{
        .smoke = true,
        .scene_path = std::filesystem::path{LG_SOURCE_DIR} /
                      "data/scenes/test_scene.json",
    }};

    REQUIRE(app.run() == 0);
}
