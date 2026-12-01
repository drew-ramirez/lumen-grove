#include "render/RenderGraph.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <utility>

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
    AccessScope read_source{};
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
        .subresourceRange = barrier.range,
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

[[nodiscard]] AccessScope join_scopes(AccessScope left, AccessScope right)
{
    return AccessScope{left.stage | right.stage, left.access | right.access};
}

[[nodiscard]] AccessScope
initial_scope(std::optional<AccessKind> access,
              VkPipelineStageFlags2 stages = VK_PIPELINE_STAGE_2_NONE)
{
    if (!access) {
        return {};
    }
    return AccessScope{
        stages == VK_PIPELINE_STAGE_2_NONE ? access_stage(*access) : stages,
        access_mask(*access),
    };
}

[[nodiscard]] bool needs_read_visibility(const AccessState& previous,
                                         AccessScope next)
{
    return !previous.entry_barrier && is_read_only(previous.scope) &&
           is_read_only(next) &&
           ((next.stage & ~previous.scope.stage) != 0 ||
            (next.access & ~previous.scope.access) != 0);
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
        state.scope = join_scopes(state.scope, next);
        state.producer = pass_name;
        return;
    }

    const auto read_source = join_scopes(state.scope, state.read_source);
    state = AccessState{.scope = next, .producer = pass_name};
    if (emitted_barrier && is_read_only(next)) {
        state.entry_barrier = barriers.size() - 1;
        state.read_source = read_source;
    }
}

[[nodiscard]] ImageSubresourceRange resolve_range(ImageSubresourceRange range,
                                                  ImageSubresourceSize size)
{
    if (range.base_mip_level >= size.mip_levels ||
        range.base_array_layer >= size.array_layers) {
        throw std::runtime_error(
            "Render graph image range starts out of bounds.");
    }
    const auto remaining_mips = size.mip_levels - range.base_mip_level;
    const auto remaining_layers = size.array_layers - range.base_array_layer;
    if (range.level_count == VK_REMAINING_MIP_LEVELS) {
        range.level_count = remaining_mips;
    }
    if (range.layer_count == VK_REMAINING_ARRAY_LAYERS) {
        range.layer_count = remaining_layers;
    }
    if (range.level_count == 0 || range.level_count > remaining_mips ||
        range.layer_count == 0 || range.layer_count > remaining_layers) {
        throw std::runtime_error(
            "Render graph image range has an invalid size.");
    }
    return range;
}

[[nodiscard]] bool ranges_overlap(ImageSubresourceRange left,
                                  ImageSubresourceRange right)
{
    return left.base_mip_level < right.base_mip_level + right.level_count &&
           right.base_mip_level < left.base_mip_level + left.level_count &&
           left.base_array_layer < right.base_array_layer + right.layer_count &&
           right.base_array_layer < left.base_array_layer + left.layer_count;
}

[[nodiscard]] bool same_dependency(const CompiledImageBarrier& left,
                                   const CompiledImageBarrier& right)
{
    return left.image == right.image &&
           left.range.aspectMask == right.range.aspectMask &&
           left.producer_pass == right.producer_pass &&
           left.consumer_pass == right.consumer_pass &&
           left.old_layout == right.old_layout &&
           left.new_layout == right.new_layout &&
           left.src_stage == right.src_stage &&
           left.src_access == right.src_access &&
           left.dst_stage == right.dst_stage &&
           left.dst_access == right.dst_access;
}

bool combine_layers(CompiledImageBarrier& previous,
                    const CompiledImageBarrier& next)
{
    auto& range = previous.range;
    if (!same_dependency(previous, next) ||
        range.baseMipLevel != next.range.baseMipLevel ||
        range.levelCount != next.range.levelCount ||
        range.baseArrayLayer + range.layerCount != next.range.baseArrayLayer) {
        return false;
    }
    range.layerCount += next.range.layerCount;
    return true;
}

bool combine_mips(CompiledImageBarrier& previous,
                  const CompiledImageBarrier& next)
{
    auto& range = previous.range;
    if (!same_dependency(previous, next) ||
        range.baseMipLevel + range.levelCount != next.range.baseMipLevel ||
        range.baseArrayLayer != next.range.baseArrayLayer ||
        range.layerCount != next.range.layerCount) {
        return false;
    }
    range.levelCount += next.range.levelCount;
    return true;
}

template <typename Merge>
void merge_image_barriers(std::vector<CompiledImageBarrier>& barriers,
                          Merge merge)
{
    auto end = barriers.begin();
    for (auto current = barriers.begin(); current != barriers.end();
         ++current) {
        if (end == barriers.begin() || !merge(*std::prev(end), *current)) {
            if (end != current) {
                *end = std::move(*current);
            }
            ++end;
        }
    }
    barriers.erase(end, barriers.end());
}

} // namespace

void RenderGraphImageStates::forget(VkImage image)
{
    images_.erase(image);
}

void RenderGraphImageStates::clear() noexcept
{
    images_.clear();
}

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
                                     std::optional<AccessKind> initial_access,
                                     ImageSubresourceSize size)
{
    if (size.mip_levels == 0 || size.array_layers == 0) {
        throw std::runtime_error(
            "Render graph image requires mips and layers.");
    }
    if (std::ranges::find(resources_, image, &RenderGraphResource::image) !=
        resources_.end()) {
        throw std::runtime_error("Render graph image is already registered.");
    }
    resources_.push_back(RenderGraphResource{
        .name = std::string{name},
        .image = image,
        .aspect = aspect,
        .initial_layout = initial_layout,
        .initial_access = initial_access,
        .size = size,
    });
    return static_cast<std::uint32_t>(resources_.size() - 1U);
}

std::uint32_t RenderGraph::add_buffer(std::string_view name,
                                      VkBuffer buffer,
                                      VkDeviceSize size,
                                      std::optional<AccessKind> initial_access,
                                      VkPipelineStageFlags2 initial_stages)
{
    buffers_.push_back(RenderGraphBuffer{
        .name = std::string{name},
        .buffer = buffer,
        .size = size,
        .initial_access = initial_access,
        .initial_stages = initial_stages,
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
                            VkPipelineStageFlags2 stages,
                            ImageSubresourceRange range)
{
    if (pass >= passes_.size() || resource >= resources_.size()) {
        throw std::runtime_error("Render graph use references an invalid id.");
    }
    range = resolve_range(range, resources_.at(resource).size);
    auto& uses = passes_.at(pass).uses;
    if (std::ranges::any_of(uses, [resource, range](const auto& use) {
            return use.resource == resource && ranges_overlap(use.range, range);
        })) {
        throw std::runtime_error(
            "Render graph image uses overlap in one pass.");
    }
    uses.push_back(RenderGraphUse{
        .resource = resource,
        .access = access,
        .stages = stages,
        .range = range,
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

CompiledRenderGraph
RenderGraph::compile(const RenderGraphImageStates& image_states) const
{
    CompiledRenderGraph compiled{
        .passes = passes_,
        .final_image_states = image_states,
    };
    auto& tracked_images = compiled.final_image_states.images_;
    std::vector<std::vector<ImageState>> states{};
    states.reserve(resources_.size());
    for (const auto& resource : resources_) {
        const auto [stored, inserted] =
            tracked_images.try_emplace(resource.image,
                                       RenderGraphImageStates::Image{
                                           .aspect = resource.aspect,
                                           .size = resource.size,
                                       });
        const auto first_scope = initial_scope(resource.initial_access);
        auto& persistent = stored->second;
        if (inserted) {
            const auto count =
                static_cast<std::size_t>(resource.size.mip_levels) *
                resource.size.array_layers;
            persistent.subresources.resize(count,
                                           {.layout = resource.initial_layout,
                                            .stage = first_scope.stage,
                                            .access = first_scope.access});
        } else if (persistent.aspect != resource.aspect ||
                   persistent.size != resource.size) {
            throw std::runtime_error("Render graph image metadata changed "
                                     "without forgetting its state.");
        }
        auto& image = states.emplace_back();
        image.reserve(persistent.subresources.size());
        for (const auto& subresource : persistent.subresources) {
            auto& state = image.emplace_back();
            state.layout = subresource.layout;
            state.access.scope = {subresource.stage, subresource.access};
            state.access.read_source = {subresource.read_source_stage,
                                        subresource.read_source_access};
            if (resource.initial_access == AccessKind::present) {
                // A newly acquired image always waits on the acquire semaphore.
                state.access = AccessState{.scope = first_scope};
            }
        }
    }
    std::vector<AccessState> buffer_states{};
    buffer_states.reserve(buffers_.size());
    for (const auto& buffer : buffers_) {
        buffer_states.push_back(
            AccessState{.scope = initial_scope(buffer.initial_access,
                                               buffer.initial_stages)});
    }

    for (const auto& pass : passes_) {
        for (const auto& use : pass.uses) {
            const auto& resource = resources_.at(use.resource);
            auto& image = states.at(use.resource);
            const auto next_layout = access_layout(use.access, resource.aspect);
            const AccessScope next{
                .stage = use.stages != VK_PIPELINE_STAGE_2_NONE
                             ? use.stages
                             : access_stage(use.access),
                .access = access_mask(use.access),
            };
            const auto& range = use.range;
            const auto end_mip = range.base_mip_level + range.level_count;
            const auto end_layer = range.base_array_layer + range.layer_count;
            for (auto mip = range.base_mip_level; mip < end_mip; ++mip) {
                const auto first_cell =
                    static_cast<std::size_t>(mip) * resource.size.array_layers;
                for (auto layer = range.base_array_layer; layer < end_layer;
                     ++layer) {
                    auto& previous = image.at(first_cell + layer);
                    const bool needs_visibility =
                        needs_read_visibility(previous.access, next);
                    const bool emit_barrier =
                        previous.layout != next_layout ||
                        has_hazard(previous.access.scope, next) ||
                        needs_visibility;
                    if (emit_barrier) {
                        const auto source =
                            needs_visibility
                                ? join_scopes(previous.access.scope,
                                              previous.access.read_source)
                                : previous.access.scope;
                        compiled.barriers.push_back(CompiledImageBarrier{
                            .resource_name = resource.name,
                            .producer_pass =
                                std::string{previous.access.producer},
                            .consumer_pass = pass.name,
                            .image = resource.image,
                            .range = {.aspectMask = resource.aspect,
                                      .baseMipLevel = mip,
                                      .levelCount = 1,
                                      .baseArrayLayer = layer,
                                      .layerCount = 1},
                            .old_layout = previous.layout,
                            .new_layout = next_layout,
                            .src_stage = source.stage,
                            .src_access = source.access,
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
            }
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

    for (std::size_t index = 0; index < resources_.size(); ++index) {
        auto& persistent = tracked_images.at(resources_.at(index).image);
        std::ranges::transform(
            states.at(index),
            persistent.subresources.begin(),
            [](const auto& state) {
                return RenderGraphImageStates::Subresource{
                    .layout = state.layout,
                    .stage = state.access.scope.stage,
                    .access = state.access.scope.access,
                    .read_source_stage = state.access.read_source.stage,
                    .read_source_access = state.access.read_source.access,
                };
            });
    }
    // Reader groups can widen barriers during compilation. Merge only after
    // those scopes are final and their vector indices are no longer used.
    merge_image_barriers(compiled.barriers, combine_layers);
    merge_image_barriers(compiled.barriers, combine_mips);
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
    case AccessKind::compute_sampled_read:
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
    case AccessKind::compute_sampled_read:
        return VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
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
    case AccessKind::compute_sampled_read:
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
