#include "compute/Field.hpp"

#include <algorithm>

namespace lg::compute {

FieldSettings clamp_field_settings(FieldSettings settings) noexcept
{
    settings.width = std::clamp(settings.width, 8U, 4096U);
    settings.height = std::clamp(settings.height, 8U, 4096U);
    settings.texel_size = std::clamp(settings.texel_size, 0.001F, 1024.0F);
    settings.damping = std::clamp(settings.damping, 0.0F, 1.0F);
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
