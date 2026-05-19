#pragma once

#include "compute/Dispatch.hpp"
#include "compute/StorageBuffer.hpp"

#include <array>
#include <cstdint>

namespace lg::compute {

inline constexpr std::uint32_t buffer_update_sample_count{4U};
inline constexpr WorkgroupSize buffer_update_local_size{64U, 1U, 1U};

struct BufferUpdateSettings {
    std::uint32_t element_count{64U};
    float amplitude{1.0F};
    float frequency{1.0F};
};

struct BufferUpdateSample {
    std::uint32_t index{0U};
    BufferUpdateElement element{};
};

struct BufferUpdateStats {
    std::uint32_t element_count{0U};
    DispatchGroups groups{1U, 1U, 1U};
    std::array<BufferUpdateSample, buffer_update_sample_count> samples{};
};

[[nodiscard]] BufferUpdateSettings
clamp_buffer_update_settings(BufferUpdateSettings settings) noexcept;
[[nodiscard]] BufferUpdateStats
make_buffer_update_stats(BufferUpdateSettings settings,
                         float time_seconds) noexcept;

} // namespace lg::compute
