#include "raytracing/AccelerationStructure.hpp"

#include <utility>

namespace lg::rt {
namespace {

void add_error(AccelerationStructureOwnershipCheck& check, std::string error)
{
    check.valid = false;
    check.errors.push_back(std::move(error));
}

[[nodiscard]] bool is_aligned(VkDeviceAddress value,
                              VkDeviceSize alignment) noexcept
{
    if (alignment <= 1U) {
        return true;
    }
    return (value % alignment) == 0U;
}

} // namespace

bool has_buffer_device_address_usage(VkBufferUsageFlags usage) noexcept
{
    return (usage & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT) != 0U;
}

bool has_acceleration_structure_storage_usage(VkBufferUsageFlags usage) noexcept
{
    return (usage & VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR) !=
           0U;
}

bool has_acceleration_structure_scratch_usage(VkBufferUsageFlags usage) noexcept
{
    return (usage & VK_BUFFER_USAGE_STORAGE_BUFFER_BIT) != 0U &&
           has_buffer_device_address_usage(usage);
}

AccelerationStructureOwnershipCheck validate_acceleration_structure_allocation(
    const AccelerationStructureAllocationDesc& allocation)
{
    AccelerationStructureOwnershipCheck check{};
    if (allocation.storage.handle == VK_NULL_HANDLE) {
        add_error(check, "AS storage buffer handle is null");
    }
    if (allocation.storage.device_address == 0U) {
        add_error(check, "AS storage buffer device address is zero");
    }
    if (allocation.storage.size_bytes == 0U) {
        add_error(check, "AS storage buffer size is zero");
    }
    if (!has_buffer_device_address_usage(allocation.storage.usage)) {
        add_error(check, "AS storage buffer is missing device address usage");
    }
    if (!has_acceleration_structure_storage_usage(allocation.storage.usage)) {
        add_error(check, "AS storage buffer is missing AS storage usage");
    }
    if (allocation.scratch.handle == VK_NULL_HANDLE) {
        add_error(check, "AS scratch buffer handle is null");
    }
    if (!has_acceleration_structure_scratch_usage(allocation.scratch.usage)) {
        add_error(check, "AS scratch buffer is missing scratch usage");
    }
    if (!is_aligned(allocation.scratch.device_address,
                    allocation.required_scratch_alignment)) {
        add_error(check, "AS scratch device address is misaligned");
    }
    if (allocation.debug_name.empty()) {
        add_error(check, "AS allocation debug name is empty");
    }
    return check;
}

} // namespace lg::rt
