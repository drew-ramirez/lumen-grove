#include "render/TangentBuilder.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

TEST_CASE("Tangent builder produces right-handed quad tangents",
          "[render][tangent]")
{
    lg::render::MeshData data{
        .vertices =
            {
                lg::render::Vertex{.position = {0.0F, 0.0F, 0.0F},
                                   .normal = {0.0F, 0.0F, 1.0F},
                                   .uv = {0.0F, 0.0F}},
                lg::render::Vertex{.position = {1.0F, 0.0F, 0.0F},
                                   .normal = {0.0F, 0.0F, 1.0F},
                                   .uv = {1.0F, 0.0F}},
                lg::render::Vertex{.position = {0.0F, 1.0F, 0.0F},
                                   .normal = {0.0F, 0.0F, 1.0F},
                                   .uv = {0.0F, 1.0F}},
            },
        .indices = {0, 1, 2},
    };

    lg::render::generate_tangents(data);

    REQUIRE_THAT(data.vertices[0].tangent.x,
                 Catch::Matchers::WithinAbs(1.0F, 0.0001F));
    REQUIRE_THAT(data.vertices[0].tangent.y,
                 Catch::Matchers::WithinAbs(0.0F, 0.0001F));
    REQUIRE_THAT(data.vertices[0].tangent.z,
                 Catch::Matchers::WithinAbs(0.0F, 0.0001F));
    REQUIRE(data.vertices[0].tangent.w == 1.0F);
}

TEST_CASE("Tangent builder falls back for degenerate UVs", "[render][tangent]")
{
    lg::render::MeshData data{
        .vertices =
            {
                lg::render::Vertex{.position = {0.0F, 0.0F, 0.0F}},
                lg::render::Vertex{.position = {1.0F, 0.0F, 0.0F}},
                lg::render::Vertex{.position = {0.0F, 1.0F, 0.0F}},
            },
        .indices = {0, 1, 2},
    };

    lg::render::generate_tangents(data);

    REQUIRE(data.vertices[0].tangent.z != 0.0F);
    REQUIRE(data.vertices[0].tangent.w == 1.0F);
}
