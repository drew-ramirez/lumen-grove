#include "compute/Dispatch.hpp"

#include <algorithm>

namespace lg::compute {
namespace {

[[nodiscard]] constexpr std::uint32_t ceil_div(std::uint32_t value,
                                               std::uint32_t divisor) noexcept
{
    return value / divisor + (value % divisor == 0U ? 0U : 1U);
}

[[nodiscard]] constexpr std::uint32_t clamp_to_one(std::uint32_t value) noexcept
{
    return std::max(value, 1U);
}

} // namespace

DispatchGroups make_dispatch_groups(DispatchExtent extent,
                                    WorkgroupSize local_size) noexcept
{
    extent.x = clamp_to_one(extent.x);
    extent.y = clamp_to_one(extent.y);
    extent.z = clamp_to_one(extent.z);
    local_size.x = clamp_to_one(local_size.x);
    local_size.y = clamp_to_one(local_size.y);
    local_size.z = clamp_to_one(local_size.z);

    return DispatchGroups{
        .x = ceil_div(extent.x, local_size.x),
        .y = ceil_div(extent.y, local_size.y),
        .z = ceil_div(extent.z, local_size.z),
    };
}

} // namespace lg::compute
