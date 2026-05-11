#include "render/RenderTargets.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("HDR scene target uses a floating-point color format",
          "[render][targets]")
{
    const auto desc = lg::render::make_hdr_render_target_desc(
        VkExtent2D{.width = 1280, .height = 720});

    REQUIRE(lg::render::is_hdr_scene_color_format(desc.format));
    REQUIRE(desc.format == VK_FORMAT_R16G16B16A16_SFLOAT);
}

TEST_CASE("HDR scene target can be rendered and sampled", "[render][targets]")
{
    const auto desc = lg::render::make_hdr_render_target_desc(
        VkExtent2D{.width = 64, .height = 32});

    REQUIRE((desc.usage & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) != 0U);
    REQUIRE((desc.usage & VK_IMAGE_USAGE_SAMPLED_BIT) != 0U);
}

TEST_CASE("Render target extents are clamped before image creation",
          "[render][targets]")
{
    const auto desc = lg::render::make_hdr_render_target_desc(
        VkExtent2D{.width = 0, .height = 0});

    REQUIRE(desc.extent.width == 1);
    REQUIRE(desc.extent.height == 1);
}

TEST_CASE("Tone map settings clamp exposure and debug mode",
          "[render][targets]")
{
    const auto low = lg::render::clamp_tone_map_settings(
        lg::render::ToneMapSettings{.exposure = -1.0F, .debug_mode = -5});
    const auto high = lg::render::clamp_tone_map_settings(
        lg::render::ToneMapSettings{.exposure = 99.0F, .debug_mode = 99});

    REQUIRE(low.exposure == 0.05F);
    REQUIRE(low.debug_mode ==
            static_cast<int>(lg::render::ToneMapDebugMode::final_color));
    REQUIRE(high.exposure == 8.0F);
    REQUIRE(high.debug_mode ==
            static_cast<int>(lg::render::ToneMapDebugMode::bloom));
}
