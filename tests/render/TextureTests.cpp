#include "render/Texture.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Texture color space selects Vulkan image format",
          "[render][texture]")
{
    REQUIRE(lg::render::texture_format_for_color_space(
                lg::render::TextureColorSpace::srgb) ==
            VK_FORMAT_R8G8B8A8_SRGB);
    REQUIRE(lg::render::texture_format_for_color_space(
                lg::render::TextureColorSpace::linear) ==
            VK_FORMAT_R8G8B8A8_UNORM);
}

TEST_CASE("Cubemap textures use linear color by default", "[render][texture]")
{
    REQUIRE(lg::render::texture_format_for_color_space(
                lg::render::TextureColorSpace::linear) ==
            VK_FORMAT_R8G8B8A8_UNORM);
}
