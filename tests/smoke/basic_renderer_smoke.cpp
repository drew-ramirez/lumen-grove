#include "assets/AssetPaths.hpp"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>

TEST_CASE("Renderer smoke assets exist", "[smoke][assets]")
{
    REQUIRE(std::filesystem::is_regular_file(
        lg::assets::asset_path("textures/checker.ppm")));
    REQUIRE(std::filesystem::is_regular_file(
        lg::assets::asset_path("textures/flat_normal.ppm")));
    REQUIRE(std::filesystem::is_regular_file(
        lg::assets::asset_path("models/simple_pyramid.obj")));
    REQUIRE(std::filesystem::is_regular_file(
        lg::assets::asset_path("models/gltf/material_triangle.gltf")));
    REQUIRE(std::filesystem::is_regular_file(
        lg::assets::asset_path("models/fallback_triangle.obj")));
}

TEST_CASE("Textured shader sources exist", "[smoke][shaders]")
{
    REQUIRE(std::filesystem::is_regular_file(
        std::filesystem::path{LG_SOURCE_DIR} / "shaders/raster/textured.vert"));
    REQUIRE(std::filesystem::is_regular_file(
        std::filesystem::path{LG_SOURCE_DIR} / "shaders/raster/textured.frag"));
    REQUIRE(std::filesystem::is_regular_file(
        std::filesystem::path{LG_SOURCE_DIR} / "shaders/common/lights.glsl"));
    REQUIRE(
        std::filesystem::is_regular_file(std::filesystem::path{LG_SOURCE_DIR} /
                                         "shaders/raster/shadow_depth.vert"));
    REQUIRE(std::filesystem::is_regular_file(
        std::filesystem::path{LG_SOURCE_DIR} / "shaders/post/fullscreen.vert"));
    REQUIRE(std::filesystem::is_regular_file(
        std::filesystem::path{LG_SOURCE_DIR} / "shaders/post/tonemap.frag"));
    REQUIRE(
        std::filesystem::is_regular_file(std::filesystem::path{LG_SOURCE_DIR} /
                                         "shaders/post/bright_extract.frag"));
    REQUIRE(std::filesystem::is_regular_file(
        std::filesystem::path{LG_SOURCE_DIR} / "shaders/post/blur.frag"));
    REQUIRE(std::filesystem::is_regular_file(
        std::filesystem::path{LG_SOURCE_DIR} / "shaders/raster/skybox.vert"));
    REQUIRE(std::filesystem::is_regular_file(
        std::filesystem::path{LG_SOURCE_DIR} / "shaders/raster/skybox.frag"));
    REQUIRE(
        std::filesystem::is_regular_file(std::filesystem::path{LG_SOURCE_DIR} /
                                         "shaders/compute/first_image.comp"));
    REQUIRE(std::filesystem::is_regular_file(
        std::filesystem::path{LG_SOURCE_DIR} / "shaders/common/pbr.glsl"));
}
