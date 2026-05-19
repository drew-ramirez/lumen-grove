#include "compute/Field.hpp"

#include <algorithm>
#include <cmath>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace lg::compute {

FieldSettings clamp_field_settings(FieldSettings settings) noexcept
{
    settings.width = std::clamp(settings.width, 8U, 4096U);
    settings.height = std::clamp(settings.height, 8U, 4096U);
    settings.texel_size = std::clamp(settings.texel_size, 0.001F, 1024.0F);
    settings.damping = std::clamp(settings.damping, 0.0F, 1.0F);
    return settings;
}

FieldSimulationSettings
clamp_field_simulation_settings(FieldSimulationSettings settings) noexcept
{
    settings.time_step = std::clamp(settings.time_step, 0.0F, 0.1F);
    settings.wave_speed = std::clamp(settings.wave_speed, 0.0F, 8.0F);
    settings.diffusion = std::clamp(settings.diffusion, 0.0F, 1.0F);
    return settings;
}

FieldBrushSettings
clamp_field_brush_settings(FieldBrushSettings settings) noexcept
{
    settings.center_uv =
        glm::clamp(settings.center_uv, glm::vec2{0.0F}, glm::vec2{1.0F});
    settings.radius = std::clamp(settings.radius, 0.001F, 1.0F);
    settings.strength = std::clamp(settings.strength, -16.0F, 16.0F);
    return settings;
}

FieldPingPongDesc
make_field_ping_pong_desc(const FieldSettings& settings) noexcept
{
    const auto clamped = clamp_field_settings(settings);
    const auto count = static_cast<VkDeviceSize>(clamped.width) *
                       static_cast<VkDeviceSize>(clamped.height);
    const auto buffer = make_storage_buffer_desc(
        sizeof(FieldCell), static_cast<std::uint32_t>(count));
    return FieldPingPongDesc{
        .extent = VkExtent2D{clamped.width, clamped.height},
        .cell_count = count,
        .buffers = {buffer, buffer},
    };
}

FieldPingPongState
make_field_ping_pong_state(const FieldSettings& settings) noexcept
{
    return FieldPingPongState{
        .desc = make_field_ping_pong_desc(settings),
        .read_index = 0U,
        .write_index = 1U,
        .generation = 1U,
    };
}

FieldDisplayStats
make_field_display_stats(const FieldSettings& settings) noexcept
{
    const auto clamped = clamp_field_settings(settings);
    const DispatchExtent extent{clamped.width, clamped.height, 1U};
    return FieldDisplayStats{
        .extent = VkExtent2D{clamped.width, clamped.height},
        .local_size = field_update_local_size,
        .groups = make_dispatch_groups(extent, field_update_local_size),
        .cell_count = clamped.width * clamped.height,
    };
}

FieldBrushStats make_field_brush_stats(const FieldSettings& settings,
                                       const FieldBrushSettings& brush) noexcept
{
    const auto clamped = clamp_field_settings(settings);
    const auto brush_settings = clamp_field_brush_settings(brush);
    const auto cell_count = clamped.width * clamped.height;
    std::uint32_t affected_count = 0U;
    if (brush_settings.enabled) {
        const float area = 3.1415926F * brush_settings.radius *
                           brush_settings.radius *
                           static_cast<float>(cell_count);
        affected_count = std::clamp(
            static_cast<std::uint32_t>(std::ceil(area)), 1U, cell_count);
    }

    return FieldBrushStats{
        .enabled = brush_settings.enabled,
        .center_uv = brush_settings.center_uv,
        .radius = brush_settings.radius,
        .affected_cell_count = affected_count,
    };
}

FieldUpdatePushConstants
make_field_update_push_constants(const FieldSettings& settings,
                                 const FieldSimulationSettings& simulation,
                                 std::uint32_t display_mode) noexcept
{
    const auto clamped = clamp_field_settings(settings);
    const auto sim = clamp_field_simulation_settings(simulation);
    return FieldUpdatePushConstants{
        .extent = glm::uvec2{clamped.width, clamped.height},
        .time_step = sim.time_step,
        .damping = clamped.damping,
        .wave_speed = sim.wave_speed,
        .diffusion = sim.diffusion,
        .display_mode = display_mode,
    };
}

FieldBrushPushConstants
make_field_brush_push_constants(const FieldSettings& settings,
                                const FieldBrushSettings& brush,
                                std::uint32_t mode) noexcept
{
    const auto clamped = clamp_field_settings(settings);
    const auto brush_settings = clamp_field_brush_settings(brush);
    return FieldBrushPushConstants{
        .extent = glm::uvec2{clamped.width, clamped.height},
        .center_uv = brush_settings.center_uv,
        .radius = brush_settings.radius,
        .strength = brush_settings.enabled ? brush_settings.strength : 0.0F,
        .mode = mode,
    };
}

std::vector<FieldCell>
step_field_reference(std::span<const FieldCell> read_cells,
                     const FieldSettings& settings,
                     const FieldSimulationSettings& simulation)
{
    const auto clamped = clamp_field_settings(settings);
    const auto sim = clamp_field_simulation_settings(simulation);
    const auto cell_count = clamped.width * clamped.height;
    std::vector<FieldCell> write_cells(cell_count);
    if (read_cells.size() < cell_count) {
        return write_cells;
    }

    const auto index_of = [width = clamped.width](std::uint32_t x,
                                                  std::uint32_t y) {
        return static_cast<std::size_t>(y * width + x);
    };
    const auto sample = [&](std::uint32_t x, std::uint32_t y) {
        const auto sx = std::min(x, clamped.width - 1U);
        const auto sy = std::min(y, clamped.height - 1U);
        return read_cells[index_of(sx, sy)].value.x;
    };

    for (std::uint32_t y = 0U; y < clamped.height; ++y) {
        for (std::uint32_t x = 0U; x < clamped.width; ++x) {
            const auto index = index_of(x, y);
            const auto current = read_cells[index].value;
            const float left = sample(x > 0U ? x - 1U : x, y);
            const float right = sample(x + 1U, y);
            const float up = sample(x, y > 0U ? y - 1U : y);
            const float down = sample(x, y + 1U);
            const float laplacian =
                left + right + up + down - (4.0F * current.x);
            const float velocity =
                (current.y + laplacian * sim.wave_speed + current.z) *
                clamped.damping;
            const float value = current.x + velocity * sim.time_step +
                                laplacian * sim.diffusion * sim.time_step;
            write_cells[index].value =
                glm::vec4{value, velocity, 0.0F, std::abs(laplacian)};
        }
    }

    return write_cells;
}

std::vector<FieldCell>
apply_field_brush_reference(std::span<const FieldCell> read_cells,
                            const FieldSettings& settings,
                            const FieldBrushSettings& brush)
{
    const auto clamped = clamp_field_settings(settings);
    const auto brush_settings = clamp_field_brush_settings(brush);
    const auto cell_count = clamped.width * clamped.height;
    std::vector<FieldCell> write_cells(cell_count);
    if (read_cells.size() < cell_count) {
        return write_cells;
    }

    std::copy_n(read_cells.begin(), cell_count, write_cells.begin());
    if (!brush_settings.enabled) {
        return write_cells;
    }

    const auto index_of = [width = clamped.width](std::uint32_t x,
                                                  std::uint32_t y) {
        return static_cast<std::size_t>(y * width + x);
    };
    for (std::uint32_t y = 0U; y < clamped.height; ++y) {
        for (std::uint32_t x = 0U; x < clamped.width; ++x) {
            const glm::vec2 uv{
                (static_cast<float>(x) + 0.5F) /
                    static_cast<float>(clamped.width),
                (static_cast<float>(y) + 0.5F) /
                    static_cast<float>(clamped.height),
            };
            const float distance = glm::length(uv - brush_settings.center_uv);
            if (distance > brush_settings.radius) {
                continue;
            }
            const float falloff = 1.0F - distance / brush_settings.radius;
            auto& cell = write_cells[index_of(x, y)].value;
            cell.z += brush_settings.strength * falloff;
        }
    }

    return write_cells;
}

FieldPingPongState swap_field_ping_pong(FieldPingPongState state) noexcept
{
    std::swap(state.read_index, state.write_index);
    return state;
}

FieldPingPongView
make_field_ping_pong_view(const FieldPingPongState& state) noexcept
{
    return FieldPingPongView{
        .read_buffer = state.desc.buffers[state.read_index],
        .write_buffer = state.desc.buffers[state.write_index],
        .read_index = state.read_index,
        .write_index = state.write_index,
    };
}

bool field_ping_pong_needs_recreate(const FieldPingPongState& current,
                                    const FieldSettings& requested) noexcept
{
    const auto next = make_field_ping_pong_desc(requested);
    return current.generation == 0U ||
           current.desc.extent.width != next.extent.width ||
           current.desc.extent.height != next.extent.height ||
           current.desc.cell_count != next.cell_count ||
           current.desc.buffers[0].byte_size != next.buffers[0].byte_size;
}

FieldPingPongState
make_next_field_ping_pong_state(const FieldPingPongState& current,
                                const FieldSettings& requested) noexcept
{
    if (!field_ping_pong_needs_recreate(current, requested)) {
        return current;
    }

    auto next = make_field_ping_pong_state(requested);
    next.generation = current.generation + 1U;
    return next;
}

} // namespace lg::compute
