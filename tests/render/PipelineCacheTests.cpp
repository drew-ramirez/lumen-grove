#include "vk/PipelineCache.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>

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

TEST_CASE("Pipeline driver cache checks its little-endian Vulkan header",
          "[vk][pipeline-cache]")
{
    std::array<std::uint8_t, 33> blob{
        32,   0,    0,    0,    // Header size
        1,    0,    0,    0,    // Header version
        0x78, 0x56, 0x34, 0x12, // Vendor
        0xEF, 0xCD, 0xAB, 0x90, // Device
        0,    1,    2,    3,    // Pipeline cache UUID
        4,    5,    6,    7,    8, 9, 10, 11, 12, 13, 14, 15, 0xFF,
    };
    VkPhysicalDeviceProperties properties{};
    properties.vendorID = 0x12345678U;
    properties.deviceID = 0x90ABCDEFU;
    std::ranges::copy(std::span{blob}.subspan<16, VK_UUID_SIZE>(),
                      std::span{properties.pipelineCacheUUID}.begin());
    std::span<const std::uint8_t> bytes{blob};
    REQUIRE(lg::vk::is_compatible_pipeline_cache(bytes, properties));

    SECTION("Truncated header")
    {
        bytes = bytes.first<31>();
    }
    SECTION("Incorrect header size")
    {
        blob.front() = 33;
    }
    SECTION("Unsupported version")
    {
        blob.at(4) = 2;
    }
    SECTION("Wrong vendor")
    {
        ++properties.vendorID;
    }
    SECTION("Wrong device")
    {
        ++properties.deviceID;
    }
    SECTION("Wrong UUID")
    {
        std::span{properties.pipelineCacheUUID}.back() = 0xFF;
    }
    REQUIRE_FALSE(lg::vk::is_compatible_pipeline_cache(bytes, properties));
}
