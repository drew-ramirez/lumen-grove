#include "render/Transparency.hpp"

#include <algorithm>

namespace lg::render {

std::vector<TransparentSortItem>
sort_transparent_back_to_front(std::span<const TransparentSortItem> items)
{
    std::vector<TransparentSortItem> sorted{items.begin(), items.end()};
    std::stable_sort(
        sorted.begin(), sorted.end(), [](const auto& left, const auto& right) {
            return left.camera_distance > right.camera_distance;
        });
    return sorted;
}

} // namespace lg::render
