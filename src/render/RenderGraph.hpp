#pragma once

#include <volk.h>

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace lg::render {

enum class AccessKind {
    color_attachment_write,
    color_attachment_read_write,
    depth_attachment_write,
    sampled_read,
    storage_image_write,
    storage_image_read,
    transfer_image_read,
    storage_buffer_write,
    storage_buffer_read_write,
    storage_buffer_read,
    vertex_storage_buffer_read,
    transfer_buffer_write,
    host_buffer_read,
    present,
};

struct RenderGraphResource {
    std::string name{};
    VkImage image{VK_NULL_HANDLE};
    VkImageAspectFlags aspect{VK_IMAGE_ASPECT_COLOR_BIT};
    VkImageLayout initial_layout{VK_IMAGE_LAYOUT_UNDEFINED};
    std::optional<AccessKind> initial_access{};
};

struct RenderGraphUse {
    std::uint32_t resource{0};
    AccessKind access{AccessKind::sampled_read};
    VkPipelineStageFlags2 stages{VK_PIPELINE_STAGE_2_NONE};
};

struct RenderGraphBuffer {
    std::string name{};
    VkBuffer buffer{VK_NULL_HANDLE};
    VkDeviceSize size{VK_WHOLE_SIZE};
};

struct RenderGraphBufferUse {
    std::uint32_t resource{0};
    AccessKind access{AccessKind::storage_buffer_read};
};

struct RenderGraphPass {
    std::string name{};
    std::vector<RenderGraphUse> uses{};
    std::vector<RenderGraphBufferUse> buffer_uses{};
};

struct CompiledImageBarrier {
    std::string resource_name{};
    std::string producer_pass{};
    std::string consumer_pass{};
    VkImage image{VK_NULL_HANDLE};
    VkImageAspectFlags aspect{VK_IMAGE_ASPECT_COLOR_BIT};
    VkImageLayout old_layout{VK_IMAGE_LAYOUT_UNDEFINED};
    VkImageLayout new_layout{VK_IMAGE_LAYOUT_UNDEFINED};
    VkPipelineStageFlags2 src_stage{VK_PIPELINE_STAGE_2_NONE};
    VkAccessFlags2 src_access{VK_ACCESS_2_NONE};
    VkPipelineStageFlags2 dst_stage{VK_PIPELINE_STAGE_2_NONE};
    VkAccessFlags2 dst_access{VK_ACCESS_2_NONE};
};

struct CompiledBufferBarrier {
    std::string resource_name{};
    std::string producer_pass{};
    std::string consumer_pass{};
    VkBuffer buffer{VK_NULL_HANDLE};
    VkDeviceSize size{VK_WHOLE_SIZE};
    VkPipelineStageFlags2 src_stage{VK_PIPELINE_STAGE_2_NONE};
    VkAccessFlags2 src_access{VK_ACCESS_2_NONE};
    VkPipelineStageFlags2 dst_stage{VK_PIPELINE_STAGE_2_NONE};
    VkAccessFlags2 dst_access{VK_ACCESS_2_NONE};
};

struct CompiledRenderGraph {
    std::vector<RenderGraphPass> passes{};
    std::vector<CompiledImageBarrier> barriers{};
    std::vector<CompiledBufferBarrier> buffer_barriers{};

    [[nodiscard]] std::span<const CompiledImageBarrier>
    barriers_for_pass(std::string_view pass_name) const;
    [[nodiscard]] std::span<const CompiledBufferBarrier>
    buffer_barriers_for_pass(std::string_view pass_name) const;
    void emit_barriers_for_pass(VkCommandBuffer command_buffer,
                                std::string_view pass_name) const;
    [[nodiscard]] std::string debug_dump() const;
};

class RenderGraph {
  public:
    [[nodiscard]] std::uint32_t
    add_image(std::string_view name,
              VkImage image,
              VkImageAspectFlags aspect,
              VkImageLayout initial_layout,
              std::optional<AccessKind> initial_access = std::nullopt);
    [[nodiscard]] std::uint32_t
    add_buffer(std::string_view name, VkBuffer buffer, VkDeviceSize size);
    [[nodiscard]] std::uint32_t add_pass(std::string_view name);
    void use_image(std::uint32_t pass,
                   std::uint32_t resource,
                   AccessKind access,
                   VkPipelineStageFlags2 stages = VK_PIPELINE_STAGE_2_NONE);
    void
    use_buffer(std::uint32_t pass, std::uint32_t resource, AccessKind access);
    [[nodiscard]] CompiledRenderGraph compile() const;

  private:
    std::vector<RenderGraphResource> resources_{};
    std::vector<RenderGraphBuffer> buffers_{};
    std::vector<RenderGraphPass> passes_{};
};

[[nodiscard]] VkImageLayout access_layout(AccessKind access,
                                          VkImageAspectFlags aspect) noexcept;
[[nodiscard]] VkPipelineStageFlags2 access_stage(AccessKind access) noexcept;
[[nodiscard]] VkAccessFlags2 access_mask(AccessKind access) noexcept;

} // namespace lg::render
