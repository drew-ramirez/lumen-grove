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

TEST_CASE("Bloom settings clamp effect controls", "[render][targets]")
{
    const auto low = lg::render::clamp_bloom_settings(
        lg::render::BloomSettings{.enabled = true,
                                  .threshold = -3.0F,
                                  .intensity = -1.0F,
                                  .radius = 0.0F,
                                  .debug_mode = -9});
    const auto high = lg::render::clamp_bloom_settings(
        lg::render::BloomSettings{.enabled = true,
                                  .threshold = 32.0F,
                                  .intensity = 99.0F,
                                  .radius = 99.0F,
                                  .debug_mode = 99});

    REQUIRE(low.threshold == 0.0F);
    REQUIRE(low.intensity == 0.0F);
    REQUIRE(low.radius == 0.5F);
    REQUIRE(low.debug_mode ==
            static_cast<int>(lg::render::BloomDebugMode::none));
    REQUIRE(high.threshold == 16.0F);
    REQUIRE(high.intensity == 4.0F);
    REQUIRE(high.radius == 8.0F);
    REQUIRE(high.debug_mode ==
            static_cast<int>(lg::render::BloomDebugMode::bloom));
}

TEST_CASE("Bloom downsample extent never reaches zero", "[render][targets]")
{
    const auto tiny = lg::render::bloom_downsample_extent(
        VkExtent2D{.width = 1, .height = 0});
    const auto half = lg::render::bloom_downsample_extent(
        VkExtent2D{.width = 1280, .height = 721});

    REQUIRE(tiny.width == 1);
    REQUIRE(tiny.height == 1);
    REQUIRE(half.width == 640);
    REQUIRE(half.height == 360);
}
