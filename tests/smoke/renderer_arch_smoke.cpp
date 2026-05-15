#include "assets/AssetPaths.hpp"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>

TEST_CASE("Renderer architecture checkpoint files are present",
          "[smoke][architecture]")
{
    const auto source = std::filesystem::path{LG_SOURCE_DIR};

    REQUIRE(std::filesystem::is_regular_file(source /
                                             "data/scenes/test_scene.json"));
    REQUIRE(std::filesystem::is_regular_file(source /
                                             "shaders/common/gpu_scene.glsl"));
    REQUIRE(std::filesystem::is_regular_file(source / "docs/architecture.md"));
    REQUIRE(std::filesystem::is_regular_file(source / "docs/known_issues.md"));
}
