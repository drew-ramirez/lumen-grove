#include "compute/QueuePolicy.hpp"

#include <algorithm>

namespace lg::compute {

std::vector<QueueFamilySupport>
query_queue_family_support(VkPhysicalDevice physical_device,
                           VkSurfaceKHR surface)
{
    if (physical_device == VK_NULL_HANDLE) {
        return {};
    }

    std::uint32_t family_count = 0U;
    vkGetPhysicalDeviceQueueFamilyProperties(
        physical_device, &family_count, nullptr);
    std::vector<VkQueueFamilyProperties> properties(family_count);
    vkGetPhysicalDeviceQueueFamilyProperties(
        physical_device, &family_count, properties.data());

    std::vector<QueueFamilySupport> support{};
    support.reserve(properties.size());
    for (std::uint32_t index = 0U; index < family_count; ++index) {
        VkBool32 present_supported = VK_FALSE;
        if (surface != VK_NULL_HANDLE) {
            (void)vkGetPhysicalDeviceSurfaceSupportKHR(
                physical_device, index, surface, &present_supported);
        }

        const auto flags = properties[index].queueFlags;
        support.push_back(QueueFamilySupport{
            .family_index = index,
            .queue_count = properties[index].queueCount,
            .graphics = (flags & VK_QUEUE_GRAPHICS_BIT) != 0U,
            .compute = (flags & VK_QUEUE_COMPUTE_BIT) != 0U,
            .present = present_supported == VK_TRUE,
        });
    }
    return support;
}

ComputeQueuePolicy
choose_compute_queue_policy(std::span<const QueueFamilySupport> families)
{
    const auto usable = [](const QueueFamilySupport& family) {
        return family.queue_count > 0U;
    };
    const auto graphics = std::find_if(
        families.begin(), families.end(), [&](const QueueFamilySupport& item) {
            return usable(item) && item.graphics;
        });
    const auto shared = std::find_if(
        families.begin(), families.end(), [&](const QueueFamilySupport& item) {
            return usable(item) && item.graphics && item.compute;
        });
    const auto dedicated = std::find_if(
        families.begin(), families.end(), [&](const QueueFamilySupport& item) {
            return usable(item) && item.compute && !item.graphics;
        });

    if (graphics != families.end() && dedicated != families.end()) {
        return ComputeQueuePolicy{
            .mode = ComputeQueueMode::dedicated_compute_available,
            .graphics_family = graphics->family_index,
            .compute_family = dedicated->family_index,
            .async_supported = true,
            .single_queue_baseline = false,
        };
    }
    if (shared != families.end()) {
        return ComputeQueuePolicy{
            .mode = ComputeQueueMode::graphics_shared,
            .graphics_family = shared->family_index,
            .compute_family = shared->family_index,
            .async_supported = false,
            .single_queue_baseline = true,
        };
    }
    return ComputeQueuePolicy{};
}

ComputeQueueStats
make_compute_queue_stats(const ComputeQueuePolicy& policy) noexcept
{
    return ComputeQueueStats{
        .mode = policy.mode,
        .graphics_family = policy.graphics_family,
        .compute_family = policy.compute_family,
        .graphics_compute_shared =
            policy.graphics_family == policy.compute_family &&
            policy.compute_family != invalid_queue_family,
        .dedicated_compute_available =
            policy.mode == ComputeQueueMode::dedicated_compute_available,
        .single_queue_baseline = policy.single_queue_baseline,
    };
}

AsyncComputeDecision
choose_async_compute_decision(const ComputeQueuePolicy& policy,
                              const AsyncComputeSettings& settings) noexcept
{
    const bool requested = settings.requested || settings.enabled_by_default;
    const bool can_enable =
        requested && policy.async_supported &&
        policy.mode == ComputeQueueMode::dedicated_compute_available;
    return AsyncComputeDecision{
        .enabled = can_enable,
        .fallback_to_single_queue = !can_enable,
        .sync_plan = can_enable
                         ? AsyncComputeSyncPlan::timeline_semaphore_handoff
                         : AsyncComputeSyncPlan::single_queue_ordering,
        .graphics_family = policy.graphics_family,
        .compute_family = policy.compute_family,
    };
}

} // namespace lg::compute
