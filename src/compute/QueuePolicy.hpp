#pragma once

#include <volk.h>

#include <cstdint>
#include <span>
#include <vector>

namespace lg::compute {

inline constexpr std::uint32_t invalid_queue_family = UINT32_MAX;

enum class ComputeQueueMode {
    dedicated_compute_unavailable,
    graphics_shared,
    dedicated_compute_available,
};

struct QueueFamilySupport {
    std::uint32_t family_index{invalid_queue_family};
    std::uint32_t queue_count{0U};
    bool graphics{false};
    bool compute{false};
    bool present{false};
};

struct ComputeQueuePolicy {
    ComputeQueueMode mode{ComputeQueueMode::dedicated_compute_unavailable};
    std::uint32_t graphics_family{invalid_queue_family};
    std::uint32_t compute_family{invalid_queue_family};
    bool async_supported{false};
    bool single_queue_baseline{true};
};

struct ComputeQueueStats {
    ComputeQueueMode mode{ComputeQueueMode::dedicated_compute_unavailable};
    std::uint32_t graphics_family{invalid_queue_family};
    std::uint32_t compute_family{invalid_queue_family};
    bool graphics_compute_shared{false};
    bool dedicated_compute_available{false};
    bool single_queue_baseline{true};
};

enum class AsyncComputeSyncPlan {
    single_queue_ordering,
    timeline_semaphore_handoff,
};

struct AsyncComputeSettings {
    bool requested{false};
    bool enabled_by_default{false};
};

struct AsyncComputeDecision {
    bool enabled{false};
    bool fallback_to_single_queue{true};
    AsyncComputeSyncPlan sync_plan{AsyncComputeSyncPlan::single_queue_ordering};
    std::uint32_t graphics_family{invalid_queue_family};
    std::uint32_t compute_family{invalid_queue_family};
};

[[nodiscard]] std::vector<QueueFamilySupport>
query_queue_family_support(VkPhysicalDevice physical_device,
                           VkSurfaceKHR surface);
[[nodiscard]] ComputeQueuePolicy
choose_compute_queue_policy(std::span<const QueueFamilySupport> families);
[[nodiscard]] ComputeQueueStats
make_compute_queue_stats(const ComputeQueuePolicy& policy) noexcept;
[[nodiscard]] AsyncComputeDecision
choose_async_compute_decision(const ComputeQueuePolicy& policy,
                              const AsyncComputeSettings& settings) noexcept;

} // namespace lg::compute
