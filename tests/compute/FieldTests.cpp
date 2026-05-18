#include "compute/Field.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <type_traits>

TEST_CASE("Field settings clamp ping-pong-safe ranges", "[compute][field]")
{
    const auto settings =
        lg::compute::clamp_field_settings(lg::compute::FieldSettings{
            .width = 1U,
            .height = 9999U,
            .texel_size = 0.0F,
            .damping = 2.0F,
        });

    REQUIRE(settings.width == 8U);
    REQUIRE(settings.height == 4096U);
    REQUIRE(settings.texel_size == Catch::Approx(0.001F));
    REQUIRE(settings.damping == Catch::Approx(1.0F));
}

TEST_CASE("Field cell layout is std430-friendly",
          "[compute][field][field-pingpong]")
{
    STATIC_REQUIRE(std::is_standard_layout_v<lg::compute::FieldCell>);
    STATIC_REQUIRE(sizeof(lg::compute::FieldCell) == 16);
    STATIC_REQUIRE(offsetof(lg::compute::FieldCell, value) == 0);
}

TEST_CASE("Field ping-pong descriptor creates two storage buffers",
          "[compute][field][field-pingpong]")
{
    const auto desc = lg::compute::make_field_ping_pong_desc(
        lg::compute::FieldSettings{.width = 64U, .height = 32U});

    REQUIRE(desc.extent.width == 64U);
    REQUIRE(desc.extent.height == 32U);
    REQUIRE(desc.cell_count == 2048U);
    REQUIRE(desc.buffers[0].element_size == sizeof(lg::compute::FieldCell));
    REQUIRE(desc.buffers[1].element_count == 2048U);
    REQUIRE(desc.buffers[0].byte_size == desc.buffers[1].byte_size);
    REQUIRE((desc.buffers[0].usage & VK_BUFFER_USAGE_STORAGE_BUFFER_BIT) != 0U);
}

TEST_CASE("Field ping-pong swap preserves active buffer roles",
          "[compute][field][field-pingpong]")
{
    const auto state = lg::compute::make_field_ping_pong_state(
        lg::compute::FieldSettings{.width = 64U, .height = 32U});
    const auto swapped = lg::compute::swap_field_ping_pong(state);
    const auto view = lg::compute::make_field_ping_pong_view(swapped);

    REQUIRE(state.read_index == 0U);
    REQUIRE(state.write_index == 1U);
    REQUIRE(state.generation == 1U);
    REQUIRE(swapped.read_index == 1U);
    REQUIRE(swapped.write_index == 0U);
    REQUIRE(view.read_index == 1U);
    REQUIRE(view.write_index == 0U);
    REQUIRE(view.read_buffer.byte_size == state.desc.buffers[1].byte_size);
}

TEST_CASE("Field ping-pong state recreates only when extent changes",
          "[compute][field][field-pingpong]")
{
    const lg::compute::FieldSettings settings{.width = 64U, .height = 32U};
    const auto first =
        lg::compute::make_next_field_ping_pong_state({}, settings);
    const auto stable =
        lg::compute::make_next_field_ping_pong_state(first, settings);
    const auto resized = lg::compute::make_next_field_ping_pong_state(
        stable, lg::compute::FieldSettings{.width = 128U, .height = 32U});

    REQUIRE(first.generation == 1U);
    REQUIRE_FALSE(lg::compute::field_ping_pong_needs_recreate(first, settings));
    REQUIRE(stable.generation == 1U);
    REQUIRE(resized.generation == 2U);
    REQUIRE(resized.desc.extent.width == 128U);
}
