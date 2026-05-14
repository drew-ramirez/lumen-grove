#include "vk/PipelineCache.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Pipeline cache reuses identical render state keys",
          "[vk][pipeline-cache]")
{
    lg::vk::PipelineCache cache{};
    auto desc =
        lg::render::make_render_state_desc(lg::render::MaterialVariant::opaque,
                                           VK_FORMAT_R16G16B16A16_SFLOAT,
                                           VK_FORMAT_D32_SFLOAT,
                                           "raster/textured.vert",
                                           "raster/textured.frag");

    const auto first = cache.intern(desc);
    const auto second = cache.intern(desc);

    REQUIRE(first == second);
    REQUIRE(cache.size() == 1);
}

TEST_CASE("Pipeline cache creates distinct material variants",
          "[vk][pipeline-cache]")
{
    lg::vk::PipelineCache cache{};
    const auto opaque = cache.intern(
        lg::render::make_render_state_desc(lg::render::MaterialVariant::opaque,
                                           VK_FORMAT_R16G16B16A16_SFLOAT,
                                           VK_FORMAT_D32_SFLOAT,
                                           "raster/textured.vert",
                                           "raster/textured.frag"));
    const auto alpha_mask = cache.intern(lg::render::make_render_state_desc(
        lg::render::MaterialVariant::alpha_mask,
        VK_FORMAT_R16G16B16A16_SFLOAT,
        VK_FORMAT_D32_SFLOAT,
        "raster/textured.vert",
        "raster/textured.frag"));
    const auto double_sided = cache.intern(lg::render::make_render_state_desc(
        lg::render::MaterialVariant::double_sided,
        VK_FORMAT_R16G16B16A16_SFLOAT,
        VK_FORMAT_D32_SFLOAT,
        "raster/textured.vert",
        "raster/textured.frag"));

    REQUIRE(opaque != alpha_mask);
    REQUIRE(opaque != double_sided);
    REQUIRE(alpha_mask != double_sided);
    REQUIRE(cache.size() == 3);
}
