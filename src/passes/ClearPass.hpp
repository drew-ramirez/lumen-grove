#pragma once

#include <volk.h>

namespace lg::passes {

class ClearPass {
  public:
    void begin(VkCommandBuffer command_buffer,
               VkImageView target_view,
               VkImageView depth_view,
               VkExtent2D extent,
               double elapsed_seconds) const;
    void end(VkCommandBuffer command_buffer) const;
};

} // namespace lg::passes
