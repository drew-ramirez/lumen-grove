#include "vk/DebugUtils.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace lg::vk {

void set_object_name(VkDevice device,
                     VkObjectType object_type,
                     std::uint64_t object_handle,
                     std::string_view name)
{
    if (device == VK_NULL_HANDLE || object_handle == 0 ||
        vkSetDebugUtilsObjectNameEXT == nullptr) {
        return;
    }

    const std::string owned_name{name};
    const VkDebugUtilsObjectNameInfoEXT name_info{
        .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT,
        .pNext = nullptr,
        .objectType = object_type,
        .objectHandle = object_handle,
        .pObjectName = owned_name.c_str(),
    };
    (void)vkSetDebugUtilsObjectNameEXT(device, &name_info);
}

ScopedCommandLabel::ScopedCommandLabel(VkCommandBuffer command_buffer,
                                       std::string_view name,
                                       float red,
                                       float green,
                                       float blue)
    : command_buffer_{command_buffer}
{
    if (command_buffer_ == VK_NULL_HANDLE ||
        vkCmdBeginDebugUtilsLabelEXT == nullptr) {
        command_buffer_ = VK_NULL_HANDLE;
        return;
    }

    const std::string owned_name{name};
    const std::array<float, 4> color{red, green, blue, 1.0F};
    const VkDebugUtilsLabelEXT label{
        .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT,
        .pNext = nullptr,
        .pLabelName = owned_name.c_str(),
        .color = {color[0], color[1], color[2], color[3]},
    };
    vkCmdBeginDebugUtilsLabelEXT(command_buffer_, &label);
}

ScopedCommandLabel::~ScopedCommandLabel()
{
    if (command_buffer_ != VK_NULL_HANDLE &&
        vkCmdEndDebugUtilsLabelEXT != nullptr) {
        vkCmdEndDebugUtilsLabelEXT(command_buffer_);
    }
}

} // namespace lg::vk
