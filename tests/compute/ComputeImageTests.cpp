#include "compute/ComputeImage.hpp"
#include "vk/ShaderInterface.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <filesystem>

TEST_CASE("Compute image stats round dispatch groups", "[compute][image]")
{
    const auto stats = lg::compute::make_compute_image_stats(
        VkExtent2D{.width = 1919U, .height = 1079U},
        VK_FORMAT_R16G16B16A16_SFLOAT,
        true);

    REQUIRE(stats.groups.x == 120U);
    REQUIRE(stats.groups.y == 68U);
    REQUIRE(stats.groups.z == 1U);
    REQUIRE(stats.local_size.x == 16U);
    REQUIRE(stats.storage_format_supported);
}

TEST_CASE("First compute image shader matches storage image interface",
          "[compute][image][shader-interface]")
{
    const auto shader_root = std::filesystem::path{LG_SOURCE_DIR} / "shaders";
    const std::array sources{shader_root / "compute/first_image.comp"};
    const auto diagnostics = lg::vk::validate_shader_sources(
        lg::vk::make_compute_image_shader_spec(), sources, shader_root);

    REQUIRE(diagnostics.empty());
}
