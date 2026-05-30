#include "render/Materials.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>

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
    REQUIRE(material.material_controls.x ==
            static_cast<float>(lg::render::MaterialAlphaMode::opaque));
    REQUIRE(material.material_controls.y == 0.5F);
    REQUIRE(material.material_controls.z == 1.0F);
    REQUIRE(static_cast<int>(lg::render::MaterialDebugMode::tangents) == 2);
    REQUIRE(static_cast<int>(lg::render::MaterialDebugMode::bitangents) == 3);
    REQUIRE(static_cast<int>(lg::render::MaterialDebugMode::metallic) == 5);
    REQUIRE(static_cast<int>(lg::render::MaterialDebugMode::occlusion) == 7);
    REQUIRE(static_cast<int>(lg::render::MaterialDebugMode::uv0) == 11);
}

TEST_CASE("Material GPU data layout stays std140 friendly",
          "[render][material]")
{
    REQUIRE(sizeof(lg::render::MaterialGpuData) == 80);
    REQUIRE(offsetof(lg::render::MaterialGpuData, base_color) == 0);
    REQUIRE(offsetof(lg::render::MaterialGpuData, pbr_factors) == 16);
    REQUIRE(offsetof(lg::render::MaterialGpuData, emissive) == 32);
    REQUIRE(offsetof(lg::render::MaterialGpuData, ibl_parameters) == 48);
    REQUIRE(offsetof(lg::render::MaterialGpuData, material_controls) == 64);
}
