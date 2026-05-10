#include "assets/AssetPaths.hpp"
#include "assets/ObjLoader.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("OBJ loader imports pyramid mesh data", "[assets][obj]")
{
    const auto mesh = lg::assets::load_obj_mesh_data(
        lg::assets::asset_path("models/simple_pyramid.obj"));

    REQUIRE(mesh.vertices.size() == 18);
    REQUIRE(mesh.indices.size() == 18);
    REQUIRE(mesh.vertices.front().uv.x >= 0.0F);
    REQUIRE(mesh.vertices.front().uv.y >= 0.0F);
    REQUIRE(mesh.vertices.front().tangent.w != 0.0F);
}

TEST_CASE("OBJ loader fills missing normals and UVs", "[assets][obj]")
{
    const auto mesh = lg::assets::load_obj_mesh_data(
        lg::assets::asset_path("models/fallback_triangle.obj"));

    REQUIRE(mesh.vertices.size() == 3);
    REQUIRE(mesh.indices.size() == 3);
    REQUIRE(mesh.vertices.front().normal.y == 1.0F);
    REQUIRE(mesh.vertices.front().uv.x == 0.0F);
    REQUIRE(mesh.vertices.front().uv.y == 0.0F);
}
