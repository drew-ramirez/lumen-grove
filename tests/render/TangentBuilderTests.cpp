#include "render/TangentBuilder.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <glm/geometric.hpp>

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

TEST_CASE("Mirrored UVs split indexed tangent frames", "[render][tangent]")
{
    const glm::vec3 normal{0.0F, 0.0F, 1.0F};
    lg::render::MeshData data{
        .vertices =
            {
                lg::render::Vertex{.position = {0.0F, 0.0F, 0.0F},
                                   .normal = normal,
                                   .uv = {0.0F, 0.0F}},
                lg::render::Vertex{.position = {1.0F, 0.0F, 0.0F},
                                   .normal = normal,
                                   .uv = {1.0F, 0.0F}},
                lg::render::Vertex{.position = {0.0F, 1.0F, 0.0F},
                                   .normal = normal,
                                   .uv = {0.0F, 1.0F}},
                lg::render::Vertex{.position = {1.0F, 1.0F, 0.0F},
                                   .normal = normal,
                                   .uv = {0.0F, 0.0F}},
            },
        .indices = {0, 1, 2, 1, 3, 2},
    };

    lg::render::generate_tangents(data);

    REQUIRE(data.vertices.size() == 6);
    REQUIRE(data.indices[1] != data.indices[3]);
    REQUIRE(data.indices[2] != data.indices[5]);
    for (std::size_t corner = 0; corner < data.indices.size(); ++corner) {
        const auto tangent = data.vertices.at(data.indices.at(corner)).tangent;
        const auto bitangent =
            glm::cross(normal, glm::vec3{tangent}) * tangent.w;
        REQUIRE(tangent.w == (corner < 3U ? 1.0F : -1.0F));
        REQUIRE_THAT(
            bitangent.x,
            Catch::Matchers::WithinAbs(corner < 3U ? 0.0F : -1.0F, 0.0001F));
        REQUIRE_THAT(
            bitangent.y,
            Catch::Matchers::WithinAbs(corner < 3U ? 1.0F : 0.0F, 0.0001F));
    }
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
