#pragma once

#include "compute/StorageBuffer.hpp"

#include <volk.h>

#include <array>
#include <cstdint>

#include <glm/vec4.hpp>

namespace lg::compute {

struct FieldSettings {
    std::uint32_t width{256U};
    std::uint32_t height{256U};
    float texel_size{1.0F};
    float damping{0.985F};
};

struct FieldCell {
    glm::vec4 value{};
};

struct FieldPingPongDesc {
    VkExtent2D extent{1U, 1U};
    VkDeviceSize cell_count{1U};
    std::array<StorageBufferDesc, 2> buffers{};
};

struct FieldPingPongState {
    FieldPingPongDesc desc{};
    std::uint32_t read_index{0U};
    std::uint32_t write_index{1U};
    std::uint64_t generation{0U};
};

struct FieldPingPongView {
    StorageBufferDesc read_buffer{};
    StorageBufferDesc write_buffer{};
    std::uint32_t read_index{0U};
    std::uint32_t write_index{1U};
};

[[nodiscard]] FieldSettings
clamp_field_settings(FieldSettings settings) noexcept;
[[nodiscard]] FieldPingPongDesc
make_field_ping_pong_desc(const FieldSettings& settings) noexcept;
[[nodiscard]] FieldPingPongState
make_field_ping_pong_state(const FieldSettings& settings) noexcept;
[[nodiscard]] FieldPingPongState
swap_field_ping_pong(FieldPingPongState state) noexcept;
[[nodiscard]] FieldPingPongView
make_field_ping_pong_view(const FieldPingPongState& state) noexcept;
[[nodiscard]] bool
field_ping_pong_needs_recreate(const FieldPingPongState& current,
                               const FieldSettings& requested) noexcept;
[[nodiscard]] FieldPingPongState
make_next_field_ping_pong_state(const FieldPingPongState& current,
                                const FieldSettings& requested) noexcept;

} // namespace lg::compute
