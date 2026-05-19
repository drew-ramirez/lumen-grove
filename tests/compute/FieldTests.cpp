#include "compute/Field.hpp"
#include "vk/ShaderInterface.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <filesystem>
#include <type_traits>
#include <vector>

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

TEST_CASE("Field simulation settings and dispatch stats are bounded",
          "[compute][field][field-compute]")
{
    const auto simulation = lg::compute::clamp_field_simulation_settings(
        lg::compute::FieldSimulationSettings{
            .time_step = 1.0F,
            .wave_speed = 99.0F,
            .diffusion = -1.0F,
        });
    const auto stats = lg::compute::make_field_display_stats(
        lg::compute::FieldSettings{.width = 257U, .height = 129U});
    const auto push_constants = lg::compute::make_field_update_push_constants(
        lg::compute::FieldSettings{.width = 257U, .height = 129U},
        lg::compute::FieldSimulationSettings{.time_step = 0.02F},
        1U);

    REQUIRE(simulation.time_step == Catch::Approx(0.1F));
    REQUIRE(simulation.wave_speed == Catch::Approx(8.0F));
    REQUIRE(simulation.diffusion == Catch::Approx(0.0F));
    REQUIRE(stats.groups.x == 17U);
    REQUIRE(stats.groups.y == 9U);
    REQUIRE(stats.cell_count == 33153U);
    STATIC_REQUIRE(sizeof(lg::compute::FieldUpdatePushConstants) == 32);
    REQUIRE(push_constants.extent.x == 257U);
    REQUIRE(push_constants.extent.y == 129U);
    REQUIRE(push_constants.display_mode == 1U);
}

TEST_CASE("Field reference step updates a ping-pong output buffer",
          "[compute][field][field-compute]")
{
    const lg::compute::FieldSettings settings{.width = 8U, .height = 8U};
    std::vector<lg::compute::FieldCell> read_cells(64U);
    read_cells[27U].value = glm::vec4{1.0F, 0.0F, 0.25F, 0.0F};

    const auto write_cells = lg::compute::step_field_reference(
        read_cells,
        settings,
        lg::compute::FieldSimulationSettings{.time_step = 0.02F});

    REQUIRE(write_cells.size() == read_cells.size());
    REQUIRE(write_cells[27U].value.x < 1.0F);
    REQUIRE(write_cells[27U].value.y < 0.0F);
    REQUIRE(write_cells[27U].value.z == Catch::Approx(0.0F));
    REQUIRE(write_cells[26U].value.w > 0.0F);
}

TEST_CASE(
    "Field update shader matches ping-pong buffer and display image interfaces",
    "[compute][field][field-compute][shader-interface]")
{
    const auto shader_root = std::filesystem::path{LG_SOURCE_DIR} / "shaders";
    const std::array sources{shader_root / "compute/field_update.comp"};
    const auto diagnostics = lg::vk::validate_shader_sources(
        lg::vk::make_field_update_shader_spec(), sources, shader_root);

    REQUIRE(diagnostics.empty());
}

TEST_CASE("Field brush settings clamp and report affected cells",
          "[compute][field][field-brush]")
{
    const auto brush =
        lg::compute::clamp_field_brush_settings(lg::compute::FieldBrushSettings{
            .center_uv = {-1.0F, 2.0F},
            .radius = 2.0F,
            .strength = 99.0F,
        });
    const auto stats = lg::compute::make_field_brush_stats(
        lg::compute::FieldSettings{.width = 16U, .height = 16U},
        lg::compute::FieldBrushSettings{.radius = 0.2F});
    const auto push_constants = lg::compute::make_field_brush_push_constants(
        lg::compute::FieldSettings{.width = 16U, .height = 16U},
        lg::compute::FieldBrushSettings{.enabled = false, .strength = 4.0F},
        2U);

    REQUIRE(brush.center_uv.x == Catch::Approx(0.0F));
    REQUIRE(brush.center_uv.y == Catch::Approx(1.0F));
    REQUIRE(brush.radius == Catch::Approx(1.0F));
    REQUIRE(brush.strength == Catch::Approx(16.0F));
    REQUIRE(stats.enabled);
    REQUIRE(stats.affected_cell_count > 0U);
    STATIC_REQUIRE(sizeof(lg::compute::FieldBrushPushConstants) == 32);
    REQUIRE(push_constants.extent.x == 16U);
    REQUIRE(push_constants.strength == Catch::Approx(0.0F));
    REQUIRE(push_constants.mode == 2U);
}

TEST_CASE("Field brush reference injects source into a writable field",
          "[compute][field][field-brush]")
{
    const lg::compute::FieldSettings settings{.width = 8U, .height = 8U};
    const std::vector<lg::compute::FieldCell> read_cells(64U);

    const auto write_cells = lg::compute::apply_field_brush_reference(
        read_cells,
        settings,
        lg::compute::FieldBrushSettings{.radius = 0.25F, .strength = 2.0F});

    REQUIRE(write_cells.size() == read_cells.size());
    REQUIRE(write_cells[27U].value.z > 0.0F);
    REQUIRE(write_cells.front().value.z == Catch::Approx(0.0F));
}

TEST_CASE("Field brush shader matches writable field buffer interface",
          "[compute][field][field-brush][shader-interface]")
{
    const auto shader_root = std::filesystem::path{LG_SOURCE_DIR} / "shaders";
    const std::array sources{shader_root / "compute/field_brush.comp"};
    const auto diagnostics = lg::vk::validate_shader_sources(
        lg::vk::make_field_brush_shader_spec(), sources, shader_root);

    REQUIRE(diagnostics.empty());
}
