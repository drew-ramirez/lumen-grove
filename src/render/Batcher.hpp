#pragma once

#include "render/DrawPacket.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace lg::render {

struct BatchKey {
    PipelineHandle pipeline{};
    MeshHandle mesh{};
    MaterialHandle material{};

    friend bool operator==(BatchKey, BatchKey) noexcept = default;
};

struct DrawBatch {
    BatchKey key{};
    std::uint32_t first_instance{0};
    std::uint32_t instance_count{0};
};

struct BatchedDraws {
    std::vector<DrawPacket> sorted_draws{};
    std::vector<DrawBatch> batches{};

    [[nodiscard]] std::uint32_t instance_count() const noexcept;
    [[nodiscard]] std::uint32_t submitted_draw_count() const noexcept;
};

[[nodiscard]] BatchedDraws
build_draw_batches(std::span<const DrawPacket> draws);

} // namespace lg::render
