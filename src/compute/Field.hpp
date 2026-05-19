#pragma once

#include "compute/Dispatch.hpp"
#include "compute/StorageBuffer.hpp"

#include <volk.h>

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include <glm/vec2.hpp>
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

inline constexpr WorkgroupSize field_update_local_size{16U, 16U, 1U};

struct FieldSimulationSettings {
    float time_step{1.0F / 60.0F};
    float wave_speed{0.45F};
    float diffusion{0.18F};
};

struct FieldUpdatePushConstants {
    glm::uvec2 extent{1U, 1U};
    float time_step{1.0F / 60.0F};
    float damping{0.985F};
    float wave_speed{0.45F};
    float diffusion{0.18F};
    std::uint32_t display_mode{0U};
    std::uint32_t pad0{0U};
};

struct FieldDisplayStats {
    VkExtent2D extent{1U, 1U};
    WorkgroupSize local_size{field_update_local_size};
    DispatchGroups groups{1U, 1U, 1U};
    std::uint32_t cell_count{1U};
};

struct FieldBrushSettings {
    bool enabled{true};
    glm::vec2 center_uv{0.5F, 0.5F};
    float radius{0.08F};
    float strength{1.0F};
};

struct FieldBrushPushConstants {
    glm::uvec2 extent{1U, 1U};
    glm::vec2 center_uv{0.5F, 0.5F};
    float radius{0.08F};
    float strength{1.0F};
    std::uint32_t mode{0U};
    std::uint32_t pad0{0U};
};

struct FieldBrushStats {
    bool enabled{false};
    glm::vec2 center_uv{0.5F, 0.5F};
    float radius{0.08F};
    std::uint32_t affected_cell_count{0U};
};

[[nodiscard]] FieldSettings
clamp_field_settings(FieldSettings settings) noexcept;
[[nodiscard]] FieldSimulationSettings
clamp_field_simulation_settings(FieldSimulationSettings settings) noexcept;
[[nodiscard]] FieldBrushSettings
clamp_field_brush_settings(FieldBrushSettings settings) noexcept;
[[nodiscard]] FieldPingPongDesc
make_field_ping_pong_desc(const FieldSettings& settings) noexcept;
[[nodiscard]] FieldPingPongState
make_field_ping_pong_state(const FieldSettings& settings) noexcept;
[[nodiscard]] FieldDisplayStats
make_field_display_stats(const FieldSettings& settings) noexcept;
[[nodiscard]] FieldBrushStats
make_field_brush_stats(const FieldSettings& settings,
                       const FieldBrushSettings& brush) noexcept;
[[nodiscard]] FieldUpdatePushConstants
make_field_update_push_constants(const FieldSettings& settings,
                                 const FieldSimulationSettings& simulation,
                                 std::uint32_t display_mode) noexcept;
[[nodiscard]] FieldBrushPushConstants
make_field_brush_push_constants(const FieldSettings& settings,
                                const FieldBrushSettings& brush,
                                std::uint32_t mode) noexcept;
[[nodiscard]] std::vector<FieldCell>
step_field_reference(std::span<const FieldCell> read_cells,
                     const FieldSettings& settings,
                     const FieldSimulationSettings& simulation);
[[nodiscard]] std::vector<FieldCell>
apply_field_brush_reference(std::span<const FieldCell> read_cells,
                            const FieldSettings& settings,
                            const FieldBrushSettings& brush);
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
