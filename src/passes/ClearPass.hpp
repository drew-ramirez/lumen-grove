#pragma once

#include <volk.h>

#include <array>

namespace lg::passes {

class ClearPass {
  public:
    void
    begin(VkCommandBuffer command_buffer,
          VkImageView target_view,
          VkImageView depth_view,
          VkExtent2D extent,
          const std::array<float, 4>& clear_color,
          VkAttachmentLoadOp color_load_op = VK_ATTACHMENT_LOAD_OP_CLEAR,
          VkAttachmentLoadOp depth_load_op = VK_ATTACHMENT_LOAD_OP_CLEAR) const;
    void end(VkCommandBuffer command_buffer) const;
};

[[nodiscard]] std::array<float, 4>
animated_clear_color(double elapsed_seconds) noexcept;

} // namespace lg::passes
