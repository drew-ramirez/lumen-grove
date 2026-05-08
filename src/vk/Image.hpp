#pragma once

#include <volk.h>

namespace lg::vk {

void transition_color_image(VkCommandBuffer command_buffer,
                            VkImage image,
                            VkImageLayout old_layout,
                            VkImageLayout new_layout,
                            VkPipelineStageFlags2 src_stage,
                            VkAccessFlags2 src_access,
                            VkPipelineStageFlags2 dst_stage,
                            VkAccessFlags2 dst_access);

} // namespace lg::vk
