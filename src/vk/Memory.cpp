#define VMA_IMPLEMENTATION
#include "vk/Memory.hpp"

#include "core/Logger.hpp"
#include "vk/Device.hpp"
#include "vk/UploadContext.hpp"
#include "vk/Validation.hpp"
#include "vk/VulkanContext.hpp"

#include <atomic>
#include <stdexcept>

namespace lg::vk {

Allocator::Allocator() = default;

Allocator::Allocator(const VulkanContext& context, const Device& device)
    : device_{device.logical_device()},
      memory_budget_extension_{device.has_memory_budget_extension()},
      check_memory_leaks_{context.checks_memory_leaks()},
      report_{context.validation_report()}
{
    VmaVulkanFunctions vulkan_functions{};
    vulkan_functions.vkGetInstanceProcAddr = vkGetInstanceProcAddr;
    vulkan_functions.vkGetDeviceProcAddr = vkGetDeviceProcAddr;

    // VMA is initialized after volk has loaded the instance and device The
    // allocator receives vkGet*ProcAddr through VMA's dynamic-function path so
    // it does not rely on statically linked Vulkan entry points
    VmaAllocatorCreateInfo create_info{};
    if (memory_budget_extension_) {
        create_info.flags = VMA_ALLOCATOR_CREATE_EXT_MEMORY_BUDGET_BIT;
    }
    create_info.physicalDevice = device.physical_device();
    create_info.device = device.logical_device();
    create_info.instance = context.instance();
    create_info.vulkanApiVersion = VK_API_VERSION_1_3;
    create_info.pVulkanFunctions = &vulkan_functions;

    if (vmaCreateAllocator(&create_info, &allocator_) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create Vulkan memory allocator.");
    }

    try {
        log().info("Vulkan memory allocator created");
        uploads_ = std::make_unique<UploadContext>(*this, device);
    } catch (...) {
        vmaDestroyAllocator(allocator_);
        throw;
    }
}

Allocator::~Allocator()
{
    uploads_.reset();
    if (allocator_ != VK_NULL_HANDLE) {
        if (check_memory_leaks_) {
            report_live_allocations();
        }
        vmaDestroyAllocator(allocator_);
        allocator_ = VK_NULL_HANDLE;
        try {
            log().info("Vulkan memory allocator destroyed");
        } catch (...) {
            // Teardown must not fail if logging is unavailable.
        }
    }
}

UploadContext& Allocator::uploads() const noexcept
{
    return *uploads_;
}

void Allocator::report_live_allocations() const noexcept
{
    VmaTotalStatistics statistics{};
    vmaCalculateStatistics(allocator_, &statistics);
    const auto count = statistics.total.statistics.allocationCount;
    if (report_ != nullptr) {
        report_->live_allocations.fetch_add(count, std::memory_order_relaxed);
    }
    try {
        if (count == 0U) {
            log().info("VMA leak check found no live allocations");
        } else {
            log().error("VMA leak check found {} live allocations ({} bytes)",
                        count,
                        statistics.total.statistics.allocationBytes);
        }
    } catch (...) {
        // The caller-owned report retains the result.
    }
}

} // namespace lg::vk
