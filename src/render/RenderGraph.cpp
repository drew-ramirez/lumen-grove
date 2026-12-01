#include "render/RenderGraph.hpp"

#include <algorithm>
#include <sstream>
#include <stdexcept>

namespace lg::render {
namespace {

struct ResourceState {
    VkImageLayout layout{VK_IMAGE_LAYOUT_UNDEFINED};
    VkPipelineStageFlags2 stage{VK_PIPELINE_STAGE_2_NONE};
    VkAccessFlags2 access{VK_ACCESS_2_NONE};
    std::string producer{"external"};
};

struct BufferState {
    VkPipelineStageFlags2 stage{VK_PIPELINE_STAGE_2_NONE};
    VkAccessFlags2 access{VK_ACCESS_2_NONE};
    std::string producer{"external"};
};

void emit_image_barrier(VkCommandBuffer command_buffer,
                        const CompiledImageBarrier& barrier)
{
    const VkImageMemoryBarrier2 image_barrier{
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
        .pNext = nullptr,
        .srcStageMask = barrier.src_stage,
        .srcAccessMask = barrier.src_access,
        .dstStageMask = barrier.dst_stage,
        .dstAccessMask = barrier.dst_access,
        .oldLayout = barrier.old_layout,
        .newLayout = barrier.new_layout,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = barrier.image,
        .subresourceRange =
            VkImageSubresourceRange{
                .aspectMask = barrier.aspect,
                .baseMipLevel = 0,
                .levelCount = VK_REMAINING_MIP_LEVELS,
                .baseArrayLayer = 0,
                .layerCount = VK_REMAINING_ARRAY_LAYERS,
            },
    };
    const VkDependencyInfo dependency{
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .pNext = nullptr,
        .dependencyFlags = 0,
        .memoryBarrierCount = 0,
        .pMemoryBarriers = nullptr,
        .bufferMemoryBarrierCount = 0,
        .pBufferMemoryBarriers = nullptr,
        .imageMemoryBarrierCount = 1,
        .pImageMemoryBarriers = &image_barrier,
    };
    vkCmdPipelineBarrier2(command_buffer, &dependency);
}

void emit_buffer_barrier(VkCommandBuffer command_buffer,
                         const CompiledBufferBarrier& barrier)
{
    const VkBufferMemoryBarrier2 buffer_barrier{
        .sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2,
        .pNext = nullptr,
        .srcStageMask = barrier.src_stage,
        .srcAccessMask = barrier.src_access,
        .dstStageMask = barrier.dst_stage,
        .dstAccessMask = barrier.dst_access,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .buffer = barrier.buffer,
        .offset = 0,
        .size = barrier.size,
    };
    const VkDependencyInfo dependency{
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .pNext = nullptr,
        .dependencyFlags = 0,
        .memoryBarrierCount = 0,
        .pMemoryBarriers = nullptr,
        .bufferMemoryBarrierCount = 1,
        .pBufferMemoryBarriers = &buffer_barrier,
        .imageMemoryBarrierCount = 0,
        .pImageMemoryBarriers = nullptr,
    };
    vkCmdPipelineBarrier2(command_buffer, &dependency);
}

[[nodiscard]] bool should_emit_barrier(const ResourceState& previous,
                                       VkImageLayout next_layout,
                                       VkAccessFlags2 next_access)
{
    if (previous.layout != next_layout) {
        return true;
    }
    const bool previous_write =
        (previous.access & (VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT |
                            VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT |
                            VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT)) != 0;
    const bool next_write =
        (next_access & (VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT |
                        VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT |
                        VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT)) != 0;
    const bool previous_storage_image =
        (previous.access & (VK_ACCESS_2_SHADER_STORAGE_READ_BIT |
                            VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT)) != 0;
    const bool next_storage_image =
        (next_access & (VK_ACCESS_2_SHADER_STORAGE_READ_BIT |
                        VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT)) != 0;
    const bool storage_image_write_hazard = previous_storage_image &&
                                            next_storage_image &&
                                            (previous_write || next_write);
    return (previous_write && !next_write) || storage_image_write_hazard;
}

[[nodiscard]] bool should_emit_buffer_barrier(const BufferState& previous,
                                              VkAccessFlags2 next_access)
{
    if (previous.access == VK_ACCESS_2_NONE) {
        return false;
    }
    const bool previous_write =
        (previous.access & VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT) != 0;
    const bool next_write =
        (next_access & VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT) != 0;
    return previous_write || next_write;
}

} // namespace

std::span<const CompiledImageBarrier>
CompiledRenderGraph::barriers_for_pass(std::string_view pass_name) const
{
    const auto first = std::find_if(
        barriers.begin(), barriers.end(), [pass_name](const auto& barrier) {
            return barrier.consumer_pass == pass_name;
        });
    if (first == barriers.end()) {
        return {};
    }

    const auto last = std::find_if_not(
        first, barriers.end(), [pass_name](const auto& barrier) {
            return barrier.consumer_pass == pass_name;
        });
    return std::span{&*first, static_cast<std::size_t>(last - first)};
}

std::span<const CompiledBufferBarrier>
CompiledRenderGraph::buffer_barriers_for_pass(std::string_view pass_name) const
{
    const auto first =
        std::find_if(buffer_barriers.begin(),
                     buffer_barriers.end(),
                     [pass_name](const auto& barrier) {
                         return barrier.consumer_pass == pass_name;
                     });
    if (first == buffer_barriers.end()) {
        return {};
    }

    const auto last = std::find_if_not(
        first, buffer_barriers.end(), [pass_name](const auto& barrier) {
            return barrier.consumer_pass == pass_name;
        });
    return std::span{&*first, static_cast<std::size_t>(last - first)};
}

void CompiledRenderGraph::emit_barriers_for_pass(
    VkCommandBuffer command_buffer, std::string_view pass_name) const
{
    for (const auto& barrier : barriers_for_pass(pass_name)) {
        emit_image_barrier(command_buffer, barrier);
    }
    for (const auto& barrier : buffer_barriers_for_pass(pass_name)) {
        emit_buffer_barrier(command_buffer, barrier);
    }
}

std::string CompiledRenderGraph::debug_dump() const
{
    std::ostringstream stream{};
    for (const auto& pass : passes) {
        stream << "pass " << pass.name << '\n';
        for (const auto& barrier : barriers_for_pass(pass.name)) {
            stream << "  barrier " << barrier.resource_name << " "
                   << barrier.producer_pass << " -> " << barrier.consumer_pass
                   << " layout " << static_cast<int>(barrier.old_layout)
                   << " -> " << static_cast<int>(barrier.new_layout) << '\n';
        }
        for (const auto& barrier : buffer_barriers_for_pass(pass.name)) {
            stream << "  buffer barrier " << barrier.resource_name << " "
                   << barrier.producer_pass << " -> " << barrier.consumer_pass
                   << '\n';
        }
    }
    return stream.str();
}

std::uint32_t RenderGraph::add_image(std::string_view name,
                                     VkImage image,
                                     VkImageAspectFlags aspect,
                                     VkImageLayout initial_layout,
                                     std::optional<AccessKind> initial_access)
{
    resources_.push_back(RenderGraphResource{
        .name = std::string{name},
        .image = image,
        .aspect = aspect,
        .initial_layout = initial_layout,
        .initial_access = initial_access,
    });
    return static_cast<std::uint32_t>(resources_.size() - 1U);
}

std::uint32_t RenderGraph::add_buffer(std::string_view name,
                                      VkBuffer buffer,
                                      VkDeviceSize size)
{
    buffers_.push_back(RenderGraphBuffer{
        .name = std::string{name},
        .buffer = buffer,
        .size = size,
    });
    return static_cast<std::uint32_t>(buffers_.size() - 1U);
}

std::uint32_t RenderGraph::add_pass(std::string_view name)
{
    passes_.push_back(RenderGraphPass{.name = std::string{name}});
    return static_cast<std::uint32_t>(passes_.size() - 1U);
}

void RenderGraph::use_image(std::uint32_t pass,
                            std::uint32_t resource,
                            AccessKind access)
{
    if (pass >= passes_.size() || resource >= resources_.size()) {
        throw std::runtime_error("Render graph use references an invalid id.");
    }
    passes_[pass].uses.push_back(RenderGraphUse{
        .resource = resource,
        .access = access,
    });
}

void RenderGraph::use_buffer(std::uint32_t pass,
                             std::uint32_t resource,
                             AccessKind access)
{
    if (pass >= passes_.size() || resource >= buffers_.size()) {
        throw std::runtime_error(
            "Render graph buffer use references an invalid id.");
    }
    passes_[pass].buffer_uses.push_back(RenderGraphBufferUse{
        .resource = resource,
        .access = access,
    });
}

CompiledRenderGraph RenderGraph::compile() const
{
    CompiledRenderGraph compiled{.passes = passes_};
    std::vector<ResourceState> states{};
    states.reserve(resources_.size());
    for (const auto& resource : resources_) {
        auto& state = states.emplace_back();
        state.layout = resource.initial_layout;
        if (const auto access = resource.initial_access) {
            state.stage = access_stage(*access);
            state.access = access_mask(*access);
        }
    }
    std::vector<BufferState> buffer_states(buffers_.size());

    for (const auto& pass : passes_) {
        for (const auto& use : pass.uses) {
            const auto& resource = resources_.at(use.resource);
            auto& previous = states.at(use.resource);
            const auto next_layout = access_layout(use.access, resource.aspect);
            const auto next_stage = access_stage(use.access);
            const auto next_access = access_mask(use.access);
            if (should_emit_barrier(previous, next_layout, next_access)) {
                compiled.barriers.push_back(CompiledImageBarrier{
                    .resource_name = resource.name,
                    .producer_pass = previous.producer,
                    .consumer_pass = pass.name,
                    .image = resource.image,
                    .aspect = resource.aspect,
                    .old_layout = previous.layout,
                    .new_layout = next_layout,
                    .src_stage = previous.stage,
                    .src_access = previous.access,
                    .dst_stage = next_stage,
                    .dst_access = next_access,
                });
            }

            previous = ResourceState{
                .layout = next_layout,
                .stage = next_stage,
                .access = next_access,
                .producer = pass.name,
            };
        }

        for (const auto& use : pass.buffer_uses) {
            const auto& resource = buffers_.at(use.resource);
            auto& previous = buffer_states.at(use.resource);
            const auto next_stage = access_stage(use.access);
            const auto next_access = access_mask(use.access);
            if (should_emit_buffer_barrier(previous, next_access)) {
                compiled.buffer_barriers.push_back(CompiledBufferBarrier{
                    .resource_name = resource.name,
                    .producer_pass = previous.producer,
                    .consumer_pass = pass.name,
                    .buffer = resource.buffer,
                    .size = resource.size,
                    .src_stage = previous.stage,
                    .src_access = previous.access,
                    .dst_stage = next_stage,
                    .dst_access = next_access,
                });
            }

            previous = BufferState{
                .stage = next_stage,
                .access = next_access,
                .producer = pass.name,
            };
        }
    }

    return compiled;
}

VkImageLayout access_layout(AccessKind access,
                            VkImageAspectFlags aspect) noexcept
{
    switch (access) {
    case AccessKind::color_attachment_write:
        return VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    case AccessKind::depth_attachment_write:
        return VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
    case AccessKind::sampled_read:
        return (aspect & VK_IMAGE_ASPECT_DEPTH_BIT) != 0U
                   ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL
                   : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    case AccessKind::storage_image_write:
    case AccessKind::storage_image_read:
        return VK_IMAGE_LAYOUT_GENERAL;
    case AccessKind::storage_buffer_write:
    case AccessKind::storage_buffer_read:
    case AccessKind::vertex_storage_buffer_read:
        return VK_IMAGE_LAYOUT_UNDEFINED;
    case AccessKind::present:
        return VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    }
    return VK_IMAGE_LAYOUT_UNDEFINED;
}

VkPipelineStageFlags2 access_stage(AccessKind access) noexcept
{
    switch (access) {
    case AccessKind::color_attachment_write:
    case AccessKind::present:
        return VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
    case AccessKind::depth_attachment_write:
        return VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT |
               VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
    case AccessKind::sampled_read:
        return VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    case AccessKind::storage_image_write:
    case AccessKind::storage_image_read:
        return VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    case AccessKind::storage_buffer_write:
        return VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    case AccessKind::storage_buffer_read:
        return VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    case AccessKind::vertex_storage_buffer_read:
        return VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT;
    }
    return VK_PIPELINE_STAGE_2_NONE;
}

VkAccessFlags2 access_mask(AccessKind access) noexcept
{
    switch (access) {
    case AccessKind::color_attachment_write:
        return VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
    case AccessKind::depth_attachment_write:
        return VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    case AccessKind::sampled_read:
        return VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
    case AccessKind::storage_image_write:
        return VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
    case AccessKind::storage_image_read:
        return VK_ACCESS_2_SHADER_STORAGE_READ_BIT;
    case AccessKind::storage_buffer_write:
        return VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
    case AccessKind::storage_buffer_read:
    case AccessKind::vertex_storage_buffer_read:
        return VK_ACCESS_2_SHADER_STORAGE_READ_BIT;
    case AccessKind::present:
        return VK_ACCESS_2_NONE;
    }
    return VK_ACCESS_2_NONE;
}

} // namespace lg::render
