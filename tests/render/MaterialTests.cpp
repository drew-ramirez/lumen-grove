#include "render/Materials.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Material GPU data exposes metallic-roughness defaults",
          "[render][material]")
{
    const lg::render::MaterialGpuData material{};

    REQUIRE(material.base_color.a == 1.0F);
    REQUIRE(material.pbr_factors.x == 0.0F);
    REQUIRE(material.pbr_factors.y > 0.0F);
    REQUIRE(material.pbr_factors.z == 1.0F);
    REQUIRE(material.pbr_factors.w ==
            static_cast<float>(lg::render::MaterialDebugMode::lit));
    REQUIRE(static_cast<int>(lg::render::MaterialDebugMode::tangents) == 2);
    REQUIRE(static_cast<int>(lg::render::MaterialDebugMode::bitangents) == 3);
    REQUIRE(static_cast<int>(lg::render::MaterialDebugMode::metallic) == 5);
    REQUIRE(static_cast<int>(lg::render::MaterialDebugMode::occlusion) == 7);
    REQUIRE(static_cast<int>(lg::render::MaterialDebugMode::uv0) == 11);
}
