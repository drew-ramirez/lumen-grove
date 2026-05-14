#include "render/Batcher.hpp"

#include <algorithm>
#include <tuple>

namespace lg::render {
namespace {

template <typename Handle>
[[nodiscard]] auto handle_sort_key(Handle handle) noexcept
{
    return std::tuple{handle.index(), handle.generation()};
}

[[nodiscard]] BatchKey batch_key(const DrawPacket& draw) noexcept
{
    return BatchKey{
        .pipeline = draw.pipeline_handle,
        .mesh = draw.mesh_handle,
        .material = draw.material_handle,
    };
}

} // namespace

std::uint32_t BatchedDraws::instance_count() const noexcept
{
    return static_cast<std::uint32_t>(sorted_draws.size());
}

std::uint32_t BatchedDraws::submitted_draw_count() const noexcept
{
    return static_cast<std::uint32_t>(batches.size());
}

BatchedDraws build_draw_batches(std::span<const DrawPacket> draws)
{
    BatchedDraws result{};
    result.sorted_draws.assign(draws.begin(), draws.end());
    std::stable_sort(
        result.sorted_draws.begin(),
        result.sorted_draws.end(),
        [](const DrawPacket& left, const DrawPacket& right) {
            return std::tuple{handle_sort_key(left.pipeline_handle),
                              handle_sort_key(left.mesh_handle),
                              handle_sort_key(left.material_handle),
                              left.sort_key} <
                   std::tuple{handle_sort_key(right.pipeline_handle),
                              handle_sort_key(right.mesh_handle),
                              handle_sort_key(right.material_handle),
                              right.sort_key};
        });

    for (std::uint32_t index = 0; index < result.sorted_draws.size(); ++index) {
        const auto key = batch_key(result.sorted_draws[index]);
        if (!result.batches.empty() && result.batches.back().key == key) {
            ++result.batches.back().instance_count;
            continue;
        }
        result.batches.push_back(DrawBatch{
            .key = key,
            .first_instance = index,
            .instance_count = 1,
        });
    }

    return result;
}

} // namespace lg::render
