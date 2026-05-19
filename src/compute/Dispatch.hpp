#pragma once

#include <cstdint>

namespace lg::compute {

struct DispatchExtent {
    std::uint32_t x{1U};
    std::uint32_t y{1U};
    std::uint32_t z{1U};
};

struct WorkgroupSize {
    std::uint32_t x{1U};
    std::uint32_t y{1U};
    std::uint32_t z{1U};
};

struct DispatchGroups {
    std::uint32_t x{1U};
    std::uint32_t y{1U};
    std::uint32_t z{1U};
};

[[nodiscard]] DispatchGroups
make_dispatch_groups(DispatchExtent extent, WorkgroupSize local_size) noexcept;

} // namespace lg::compute
