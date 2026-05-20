#pragma once

#include <string>
#include <vector>

#include <volk.h>

namespace lg::rt {

struct GpuAddressedBufferDesc {
    VkBuffer handle{VK_NULL_HANDLE};
    VkDeviceAddress device_address{0U};
    VkDeviceSize size_bytes{0U};
    VkBufferUsageFlags usage{0U};
    std::string debug_name{};
};

struct AccelerationStructureAllocationDesc {
    VkAccelerationStructureTypeKHR type{
        VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR};
    GpuAddressedBufferDesc storage{};
    GpuAddressedBufferDesc scratch{};
    VkDeviceSize required_scratch_alignment{1U};
    std::string debug_name{};
};

struct AccelerationStructureOwnershipCheck {
    bool valid{true};
    std::vector<std::string> errors{};
};

[[nodiscard]] bool
has_buffer_device_address_usage(VkBufferUsageFlags usage) noexcept;
[[nodiscard]] bool
has_acceleration_structure_storage_usage(VkBufferUsageFlags usage) noexcept;
[[nodiscard]] bool
has_acceleration_structure_scratch_usage(VkBufferUsageFlags usage) noexcept;
[[nodiscard]] AccelerationStructureOwnershipCheck
validate_acceleration_structure_allocation(
    const AccelerationStructureAllocationDesc& allocation);

} // namespace lg::rt
