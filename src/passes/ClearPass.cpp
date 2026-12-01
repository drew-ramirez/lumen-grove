#include "passes/ClearPass.hpp"

#include "render/RenderState.hpp"

#include <array>
#include <cmath>

namespace lg::passes {

void ClearPass::begin(VkCommandBuffer command_buffer,
                      VkImageView target_view,
                      VkImageView depth_view,
                      VkExtent2D extent,
                      const std::array<float, 4>& color,
                      VkAttachmentLoadOp color_load_op,
                      VkAttachmentLoadOp depth_load_op) const
{
    const VkClearValue clear_value{
        .color = {.float32 = {color[0], color[1], color[2], color[3]}},
    };
    const VkRenderingAttachmentInfo color_attachment{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .pNext = nullptr,
        .imageView = target_view,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .resolveMode = VK_RESOLVE_MODE_NONE,
        .resolveImageView = VK_NULL_HANDLE,
        .resolveImageLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        .loadOp = color_load_op,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = clear_value,
    };
    const VkClearValue depth_clear_value{
        .depthStencil = {.depth = render::reversed_depth_clear_value,
                         .stencil = 0},
    };
    const VkRenderingAttachmentInfo depth_attachment{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .pNext = nullptr,
        .imageView = depth_view,
        .imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
        .resolveMode = VK_RESOLVE_MODE_NONE,
        .resolveImageView = VK_NULL_HANDLE,
        .resolveImageLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        .loadOp = depth_load_op,
        .storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
        .clearValue = depth_clear_value,
    };
    const VkRenderingInfo rendering_info{
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .pNext = nullptr,
        .flags = 0,
        .renderArea =
            VkRect2D{
                .offset = VkOffset2D{.x = 0, .y = 0},
                .extent = extent,
            },
        .layerCount = 1,
        .viewMask = 0,
        .colorAttachmentCount = 1,
        .pColorAttachments = &color_attachment,
        .pDepthAttachment =
            depth_view == VK_NULL_HANDLE ? nullptr : &depth_attachment,
        .pStencilAttachment = nullptr,
    };
    vkCmdBeginRendering(command_buffer, &rendering_info);
}

void ClearPass::end(VkCommandBuffer command_buffer) const
{
    vkCmdEndRendering(command_buffer);
}

std::array<float, 4> animated_clear_color(double elapsed_seconds) noexcept
{
    const float pulse =
        0.5F + 0.5F * std::sin(static_cast<float>(elapsed_seconds));
    return std::array<float, 4>{
        0.04F + 0.08F * pulse,
        0.08F + 0.05F * (1.0F - pulse),
        0.14F + 0.18F * pulse,
        1.0F,
    };
}

} // namespace lg::passes
