#include "compute/BufferUpdate.hpp"
#include "vk/ShaderInterface.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <filesystem>

TEST_CASE("Buffer update settings clamp dispatchable element counts",
          "[compute][buffer-update]")
{
    const auto settings = lg::compute::clamp_buffer_update_settings(
        lg::compute::BufferUpdateSettings{
            .element_count = 0U,
            .amplitude = 99.0F,
            .frequency = 99.0F,
        });

    REQUIRE(settings.element_count == 1U);
    REQUIRE(settings.amplitude == 8.0F);
    REQUIRE(settings.frequency == 16.0F);
}

TEST_CASE("Buffer update stats expose small deterministic samples",
          "[compute][buffer-update]")
{
    const auto stats = lg::compute::make_buffer_update_stats(
        lg::compute::BufferUpdateSettings{
            .element_count = 130U,
            .amplitude = 2.0F,
            .frequency = 1.0F,
        },
        0.0F);

    REQUIRE(stats.groups.x == 3U);
    REQUIRE(stats.samples.front().index == 0U);
    REQUIRE(stats.samples.back().index == 129U);
    REQUIRE(stats.samples.front().element.value.w == 1.0F);
}

TEST_CASE("Buffer update shader matches storage buffer interface",
          "[compute][buffer-update][shader-interface]")
{
    const auto shader_root = std::filesystem::path{LG_SOURCE_DIR} / "shaders";
    const std::array sources{shader_root / "compute/buffer_update.comp"};
    const auto diagnostics = lg::vk::validate_shader_sources(
        lg::vk::make_buffer_update_shader_spec(), sources, shader_root);

    REQUIRE(diagnostics.empty());
}
