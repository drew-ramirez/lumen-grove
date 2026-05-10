#include "render/Mesh.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>

TEST_CASE("Vertex layout matches shader input contract", "[render][mesh]")
{
    const auto binding = lg::render::vertex_binding_description();
    const auto attributes = lg::render::vertex_attribute_descriptions();

    REQUIRE(binding.binding == 0);
    REQUIRE(binding.stride == sizeof(lg::render::Vertex));
    REQUIRE(binding.inputRate == VK_VERTEX_INPUT_RATE_VERTEX);

    REQUIRE(attributes[0].location == 0);
    REQUIRE(attributes[0].binding == 0);
    REQUIRE(attributes[0].format == VK_FORMAT_R32G32B32_SFLOAT);
    REQUIRE(attributes[0].offset == offsetof(lg::render::Vertex, position));

    REQUIRE(attributes[1].location == 1);
    REQUIRE(attributes[1].binding == 0);
    REQUIRE(attributes[1].format == VK_FORMAT_R32G32B32_SFLOAT);
    REQUIRE(attributes[1].offset == offsetof(lg::render::Vertex, color));

    REQUIRE(attributes[2].location == 2);
    REQUIRE(attributes[2].binding == 0);
    REQUIRE(attributes[2].format == VK_FORMAT_R32G32B32_SFLOAT);
    REQUIRE(attributes[2].offset == offsetof(lg::render::Vertex, normal));

    REQUIRE(attributes[3].location == 3);
    REQUIRE(attributes[3].binding == 0);
    REQUIRE(attributes[3].format == VK_FORMAT_R32G32_SFLOAT);
    REQUIRE(attributes[3].offset == offsetof(lg::render::Vertex, uv));

    REQUIRE(attributes[4].location == 4);
    REQUIRE(attributes[4].binding == 0);
    REQUIRE(attributes[4].format == VK_FORMAT_R32G32B32A32_SFLOAT);
    REQUIRE(attributes[4].offset == offsetof(lg::render::Vertex, tangent));
}
