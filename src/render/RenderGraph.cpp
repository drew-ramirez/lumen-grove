#include "render/RenderGraph.hpp"

#include <algorithm>
#include <cstddef>
#include <sstream>
#include <stdexcept>

namespace lg::render {
namespace {

struct AccessScope {
    VkPipelineStageFlags2 stage{VK_PIPELINE_STAGE_2_NONE};
    VkAccessFlags2 access{VK_ACCESS_2_NONE};
};

struct AccessState {
    AccessScope scope{};
    std::string_view producer{"external"};
    std::optional<std::size_t> entry_barrier{};
};

struct ImageState {
    VkImageLayout layout{VK_IMAGE_LAYOUT_UNDEFINED};
    AccessState access{};
};

[[nodiscard]] VkImageMemoryBarrier2
image_memory_barrier(const CompiledImageBarrier& barrier)
{
    return VkImageMemoryBarrier2{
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
}

[[nodiscard]] VkBufferMemoryBarrier2
buffer_memory_barrier(const CompiledBufferBarrier& barrier)
{
    return VkBufferMemoryBarrier2{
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
}

[[nodiscard]] bool has_write(VkAccessFlags2 access)
{
    constexpr auto writes = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT |
                            VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT |
                            VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT |
                            VK_ACCESS_2_TRANSFER_WRITE_BIT;
    return (access & writes) != 0;
}

[[nodiscard]] bool has_hazard(AccessScope previous, AccessScope next)
{
    return previous.access != VK_ACCESS_2_NONE &&
           next.access != VK_ACCESS_2_NONE &&
           (has_write(previous.access) || has_write(next.access));
}

[[nodiscard]] bool is_read_only(AccessScope scope)
{
    return scope.access != VK_ACCESS_2_NONE && !has_write(scope.access);
}

template <typename Barrier>
void advance_access(AccessState& state,
                    AccessScope next,
                    std::string_view pass_name,
                    std::vector<Barrier>& barriers,
                    bool emitted_barrier)
{
    if (!emitted_barrier && is_read_only(state.scope) && is_read_only(next)) {
        // Every reader must see the preceding write or layout transition.
        // The next writer must in turn wait for the whole group of readers.
        if (state.entry_barrier) {
            auto& entry = barriers.at(*state.entry_barrier);
            entry.dst_stage |= next.stage;
            entry.dst_access |= next.access;
        }
        state.scope.stage |= next.stage;
        state.scope.access |= next.access;
        state.producer = pass_name;
        return;
    }

    state = AccessState{.scope = next, .producer = pass_name};
    if (emitted_barrier && is_read_only(next)) {
        state.entry_barrier = barriers.size() - 1;
    }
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
    const auto images = barriers_for_pass(pass_name);
    const auto buffers = buffer_barriers_for_pass(pass_name);
    if (images.empty() && buffers.empty()) {
        return;
    }

    std::vector<VkImageMemoryBarrier2> native_images{};
    native_images.reserve(images.size());
    for (const auto& barrier : images) {
        native_images.push_back(image_memory_barrier(barrier));
    }
    std::vector<VkBufferMemoryBarrier2> native_buffers{};
    native_buffers.reserve(buffers.size());
    for (const auto& barrier : buffers) {
        native_buffers.push_back(buffer_memory_barrier(barrier));
    }

    const VkDependencyInfo dependency{
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .pNext = nullptr,
        .dependencyFlags = 0,
        .memoryBarrierCount = 0,
        .pMemoryBarriers = nullptr,
        .bufferMemoryBarrierCount =
            static_cast<std::uint32_t>(native_buffers.size()),
        .pBufferMemoryBarriers = native_buffers.data(),
        .imageMemoryBarrierCount =
            static_cast<std::uint32_t>(native_images.size()),
        .pImageMemoryBarriers = native_images.data(),
    };
    vkCmdPipelineBarrier2(command_buffer, &dependency);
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
                            AccessKind access,
                            VkPipelineStageFlags2 stages)
{
    if (pass >= passes_.size() || resource >= resources_.size()) {
        throw std::runtime_error("Render graph use references an invalid id.");
    }
    auto& uses = passes_.at(pass).uses;
    if (std::ranges::find(uses, resource, &RenderGraphUse::resource) !=
        uses.end()) {
        throw std::runtime_error(
            "Render graph image is declared twice in one pass.");
    }
    uses.push_back(RenderGraphUse{
        .resource = resource,
        .access = access,
        .stages = stages,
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
    auto& uses = passes_.at(pass).buffer_uses;
    if (std::ranges::find(uses, resource, &RenderGraphBufferUse::resource) !=
        uses.end()) {
        throw std::runtime_error(
            "Render graph buffer is declared twice in one pass.");
    }
    uses.push_back(RenderGraphBufferUse{
        .resource = resource,
        .access = access,
    });
}

CompiledRenderGraph RenderGraph::compile() const
{
    CompiledRenderGraph compiled{.passes = passes_};
    std::vector<ImageState> states{};
    states.reserve(resources_.size());
    for (const auto& resource : resources_) {
        auto& state = states.emplace_back();
        state.layout = resource.initial_layout;
        if (const auto access = resource.initial_access) {
            state.access.scope =
                AccessScope{access_stage(*access), access_mask(*access)};
        }
    }
    std::vector<AccessState> buffer_states(buffers_.size());

    for (const auto& pass : passes_) {
        for (const auto& use : pass.uses) {
            const auto& resource = resources_.at(use.resource);
            auto& previous = states.at(use.resource);
            const auto next_layout = access_layout(use.access, resource.aspect);
            const AccessScope next{
                .stage = use.stages != VK_PIPELINE_STAGE_2_NONE
                             ? use.stages
                             : access_stage(use.access),
                .access = access_mask(use.access),
            };
            const bool emit_barrier = previous.layout != next_layout ||
                                      has_hazard(previous.access.scope, next);
            if (emit_barrier) {
                compiled.barriers.push_back(CompiledImageBarrier{
                    .resource_name = resource.name,
                    .producer_pass = std::string{previous.access.producer},
                    .consumer_pass = pass.name,
                    .image = resource.image,
                    .aspect = resource.aspect,
                    .old_layout = previous.layout,
                    .new_layout = next_layout,
                    .src_stage = previous.access.scope.stage,
                    .src_access = previous.access.scope.access,
                    .dst_stage = next.stage,
                    .dst_access = next.access,
                });
            }
            previous.layout = next_layout;
            advance_access(previous.access,
                           next,
                           pass.name,
                           compiled.barriers,
                           emit_barrier);
        }

        for (const auto& use : pass.buffer_uses) {
            const auto& resource = buffers_.at(use.resource);
            auto& previous = buffer_states.at(use.resource);
            const AccessScope next{access_stage(use.access),
                                   access_mask(use.access)};
            const bool emit_barrier = has_hazard(previous.scope, next);
            if (emit_barrier) {
                compiled.buffer_barriers.push_back(CompiledBufferBarrier{
                    .resource_name = resource.name,
                    .producer_pass = std::string{previous.producer},
                    .consumer_pass = pass.name,
                    .buffer = resource.buffer,
                    .size = resource.size,
                    .src_stage = previous.scope.stage,
                    .src_access = previous.scope.access,
                    .dst_stage = next.stage,
                    .dst_access = next.access,
                });
            }

            advance_access(previous,
                           next,
                           pass.name,
                           compiled.buffer_barriers,
                           emit_barrier);
        }
    }

    return compiled;
}

VkImageLayout access_layout(AccessKind access,
                            VkImageAspectFlags aspect) noexcept
{
    switch (access) {
    case AccessKind::color_attachment_write:
    case AccessKind::color_attachment_read_write:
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
    case AccessKind::transfer_image_read:
        return VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    case AccessKind::storage_buffer_write:
    case AccessKind::storage_buffer_read_write:
    case AccessKind::storage_buffer_read:
    case AccessKind::vertex_storage_buffer_read:
    case AccessKind::transfer_buffer_write:
    case AccessKind::host_buffer_read:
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
    case AccessKind::color_attachment_read_write:
    case AccessKind::present:
        return VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
    case AccessKind::depth_attachment_write:
        return VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT |
               VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
    case AccessKind::sampled_read:
        return VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    case AccessKind::storage_image_write:
    case AccessKind::storage_image_read:
    case AccessKind::storage_buffer_write:
    case AccessKind::storage_buffer_read_write:
        return VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    case AccessKind::storage_buffer_read:
        return VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    case AccessKind::vertex_storage_buffer_read:
        return VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT;
    case AccessKind::transfer_image_read:
    case AccessKind::transfer_buffer_write:
        return VK_PIPELINE_STAGE_2_COPY_BIT;
    case AccessKind::host_buffer_read:
        return VK_PIPELINE_STAGE_2_HOST_BIT;
    }
    return VK_PIPELINE_STAGE_2_NONE;
}

VkAccessFlags2 access_mask(AccessKind access) noexcept
{
    switch (access) {
    case AccessKind::color_attachment_write:
        return VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
    case AccessKind::color_attachment_read_write:
        return VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT |
               VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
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
    case AccessKind::storage_buffer_read_write:
        return VK_ACCESS_2_SHADER_STORAGE_READ_BIT |
               VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
    case AccessKind::storage_buffer_read:
    case AccessKind::vertex_storage_buffer_read:
        return VK_ACCESS_2_SHADER_STORAGE_READ_BIT;
    case AccessKind::transfer_image_read:
        return VK_ACCESS_2_TRANSFER_READ_BIT;
    case AccessKind::transfer_buffer_write:
        return VK_ACCESS_2_TRANSFER_WRITE_BIT;
    case AccessKind::host_buffer_read:
        return VK_ACCESS_2_HOST_READ_BIT;
    case AccessKind::present:
        return VK_ACCESS_2_NONE;
    }
    return VK_ACCESS_2_NONE;
}

} // namespace lg::render
