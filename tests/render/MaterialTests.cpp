#include "render/Materials.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Material GPU data exposes Blinn-Phong defaults",
          "[render][material]")
{
    const lg::render::MaterialGpuData material{};

    REQUIRE(material.base_color.a == 1.0F);
    REQUIRE(material.shading.x > 0.0F);
    REQUIRE(material.shading.y >= 1.0F);
    REQUIRE(material.shading.z ==
            static_cast<float>(lg::render::MaterialDebugMode::lit));
}
