#pragma once

#include "render/AdvancedRasterPipeline.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace lg::render {

struct TransparentSortItem {
    std::uint32_t draw_index{0U};
    float camera_distance{0.0F};
};

[[nodiscard]] std::vector<TransparentSortItem>
sort_transparent_back_to_front(std::span<const TransparentSortItem> items);

} // namespace lg::render
