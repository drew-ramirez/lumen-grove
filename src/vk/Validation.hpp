#pragma once

#include <atomic>
#include <cstdint>

namespace lg::vk {

struct ValidationOptions {
    bool synchronization{false};
    bool gpu_assisted{false};
    bool check_memory_leaks{false};
};

struct ValidationReport {
    std::atomic<std::uint32_t> errors{0};
    std::atomic<std::uint32_t> live_allocations{0};
    std::uint32_t rendered_frames{0};
};

} // namespace lg::vk
