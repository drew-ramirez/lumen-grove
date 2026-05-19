#include "passes/ParticlePass.hpp"

#include "render/RenderState.hpp"
#include "vk/DebugUtils.hpp"
#include "vk/Device.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace lg::passes {
namespace {

struct ParticleUpdatePushConstants {
    std::uint32_t particle_count{1U};
    float dt{1.0F / 60.0F};
    float gravity_x{0.0F};
    float gravity_y{-0.35F};
    float gravity_z{0.0F};
    float max_lifetime{6.0F};
    std::uint32_t seed{1U};
    std::uint32_t pad0{0U};
};

static_assert(sizeof(ParticleUpdatePushConstants) == 32);

struct ParticleRenderPushConstants {
    std::uint32_t particle_count{1U};
    float viewport_aspect{1.0F};
    float world_scale{4.0F};
    float alpha_scale{0.8F};
};

static_assert(sizeof(ParticleRenderPushConstants) == 16);

std::filesystem::path shader_path(const char* relative_path)
{
    return std::filesystem::path{LG_SHADER_DIR} / relative_path;
}

std::filesystem::path shader_source_path(const char* relative_path)
{
    return std::filesystem::path{LG_SOURCE_DIR} / "shaders" / relative_path;
}

[[nodiscard]] bool same_settings(const compute::ParticleSimSettings& left,
                                 const compute::ParticleSimSettings& right)
{
    return left.particle_count == right.particle_count &&
           left.lifetime_seconds == right.lifetime_seconds &&
           left.spawn_radius == right.spawn_radius &&
           left.initial_speed == right.initial_speed &&
           left.gravity == right.gravity && left.seed == right.seed;
}

} // namespace

ParticlePass::ParticlePass(const vk::Device& device,
                           const vk::Allocator& allocator,
                           vk::PipelineCache& pipeline_cache,
                           VkFormat color_format)
    : device_{device.logical_device()}, allocator_{&allocator},
      pipeline_cache_{&pipeline_cache},
      vertex_shader_{device_,
                     shader_path("raster/particle_billboard.vert.spv")},
      fragment_shader_{device_,
                       shader_path("raster/particle_billboard.frag.spv")}
{
    create_pipelines(color_format);
    create_descriptor_set();
    create_particle_buffer(compute::ParticleSimSettings{});
    reset_particles(compute::ParticleSimSettings{});
}

render::ParticleStats
ParticlePass::update(std::span<render::Particle> particles,
                     float delta_seconds) const noexcept
{
    return render::update_particles(particles, delta_seconds);
}

render::AdvancedRasterPassDesc ParticlePass::pass_desc() const noexcept
{
    return render::advanced_raster_pass_desc(
        render::AdvancedRasterPassKind::particle_billboard);
}

void ParticlePass::recreate(VkFormat color_format)
{
    create_pipelines(color_format);
}

void ParticlePass::prepare(const compute::ParticleSimSettings& settings,
                           const compute::SimulationStep& step)
{
    const auto clamped = compute::clamp_particle_sim_settings(settings);
    const bool missing_buffer = particle_buffer_.handle() == VK_NULL_HANDLE;
    const bool count_changed =
        current_settings_.has_value() &&
        current_settings_->particle_count != clamped.particle_count;
    if (missing_buffer || count_changed) {
        create_particle_buffer(clamped);
    }

    if (!current_settings_.has_value() ||
        !same_settings(*current_settings_, clamped) || step.reset_requested) {
        reset_particles(clamped);
    }

    stats_ = compute::make_particle_render_stats(clamped, true);
}

void ParticlePass::record_update(VkCommandBuffer command_buffer,
                                 const compute::ParticleSimSettings& settings,
                                 const compute::SimulationStep& step)
{
    if (descriptor_set_ == VK_NULL_HANDLE ||
        particle_buffer_.handle() == VK_NULL_HANDLE || !step.should_dispatch) {
        return;
    }

    const auto clamped = compute::clamp_particle_sim_settings(settings);
    emit_host_to_compute_barrier(command_buffer);
    update_pipeline_.bind(command_buffer);
    vkCmdBindDescriptorSets(command_buffer,
                            VK_PIPELINE_BIND_POINT_COMPUTE,
                            update_pipeline_.layout(),
                            0,
                            1,
                            &descriptor_set_,
                            0,
                            nullptr);
    const ParticleUpdatePushConstants push_constants{
        .particle_count = clamped.particle_count,
        .dt = step.dt,
        .gravity_x = clamped.gravity.x,
        .gravity_y = clamped.gravity.y,
        .gravity_z = clamped.gravity.z,
        .max_lifetime = clamped.lifetime_seconds,
        .seed = step.seed,
    };
    vkCmdPushConstants(command_buffer,
                       update_pipeline_.layout(),
                       VK_SHADER_STAGE_COMPUTE_BIT,
                       0,
                       sizeof(ParticleUpdatePushConstants),
                       &push_constants);
    vkCmdDispatch(command_buffer,
                  stats_.update_groups.x,
                  stats_.update_groups.y,
                  stats_.update_groups.z);
}

void ParticlePass::record_render(
    VkCommandBuffer command_buffer,
    VkImageView target_view,
    VkExtent2D extent,
    const compute::ParticleSimSettings& settings) const
{
    if (descriptor_set_ == VK_NULL_HANDLE ||
        render_pipeline_.pipeline == nullptr ||
        particle_buffer_.handle() == VK_NULL_HANDLE ||
        target_view == VK_NULL_HANDLE) {
        return;
    }

    const auto clamped = compute::clamp_particle_sim_settings(settings);
    const auto aspect = extent.height == 0U
                            ? 1.0F
                            : static_cast<float>(extent.width) /
                                  static_cast<float>(extent.height);
    const ParticleRenderPushConstants push_constants{
        .particle_count = clamped.particle_count,
        .viewport_aspect = aspect,
        .world_scale = std::max(clamped.spawn_radius * 2.75F, 1.0F),
        .alpha_scale = 0.85F,
    };
    const VkRenderingAttachmentInfo color_attachment{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .pNext = nullptr,
        .imageView = target_view,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .resolveMode = VK_RESOLVE_MODE_NONE,
        .resolveImageView = VK_NULL_HANDLE,
        .resolveImageLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        .loadOp = VK_ATTACHMENT_LOAD_OP_LOAD,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = VkClearValue{},
    };
    const VkRenderingInfo rendering_info{
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .pNext = nullptr,
        .flags = 0,
        .renderArea = VkRect2D{.offset = VkOffset2D{}, .extent = extent},
        .layerCount = 1,
        .viewMask = 0,
        .colorAttachmentCount = 1,
        .pColorAttachments = &color_attachment,
        .pDepthAttachment = nullptr,
        .pStencilAttachment = nullptr,
    };

    vkCmdBeginRendering(command_buffer, &rendering_info);

    const VkViewport viewport{
        .x = 0.0F,
        .y = 0.0F,
        .width = static_cast<float>(extent.width),
        .height = static_cast<float>(extent.height),
        .minDepth = 0.0F,
        .maxDepth = 1.0F,
    };
    const VkRect2D scissor{.offset = VkOffset2D{}, .extent = extent};
    vkCmdBindPipeline(command_buffer,
                      VK_PIPELINE_BIND_POINT_GRAPHICS,
                      render_pipeline_.pipeline->handle());
    vkCmdSetViewport(command_buffer, 0, 1, &viewport);
    vkCmdSetScissor(command_buffer, 0, 1, &scissor);
    vkCmdBindDescriptorSets(command_buffer,
                            VK_PIPELINE_BIND_POINT_GRAPHICS,
                            render_pipeline_.pipeline->layout(),
                            0,
                            1,
                            &descriptor_set_,
                            0,
                            nullptr);
    vkCmdPushConstants(command_buffer,
                       render_pipeline_.pipeline->layout(),
                       VK_SHADER_STAGE_VERTEX_BIT,
                       0,
                       sizeof(ParticleRenderPushConstants),
                       &push_constants);
    vkCmdDraw(command_buffer, 6, clamped.particle_count, 0, 0);
    vkCmdEndRendering(command_buffer);
}

void ParticlePass::create_pipelines(VkFormat color_format)
{
    if (device_ == VK_NULL_HANDLE || pipeline_cache_ == nullptr) {
        throw std::runtime_error("Cannot create particle pipelines.");
    }

    const VkDescriptorSetLayoutBinding particle_binding{
        .binding = 0,
        .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT | VK_SHADER_STAGE_VERTEX_BIT,
        .pImmutableSamplers = nullptr,
    };
    const std::array bindings{particle_binding};
    const VkPushConstantRange update_push_constants{
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
        .offset = 0,
        .size = sizeof(ParticleUpdatePushConstants),
    };
    const auto update_shader_spec = vk::make_particle_update_shader_spec();
    update_pipeline_ =
        compute::ComputePipeline{compute::ComputePipelineCreateInfo{
            .device = device_,
            .shader_path = shader_path("compute/particle_update.comp.spv"),
            .shader_source_path =
                shader_source_path("compute/particle_update.comp"),
            .shader_include_root =
                std::filesystem::path{LG_SOURCE_DIR} / "shaders",
            .descriptor_bindings = bindings,
            .push_constant_ranges = std::span{&update_push_constants, 1},
            .shader_interface = &update_shader_spec,
            .debug_name = "GPU Particle Update",
        }};

    const std::array descriptor_layouts{
        update_pipeline_.descriptor_set_layout()};
    const VkPushConstantRange render_push_constants{
        .stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
        .offset = 0,
        .size = sizeof(ParticleRenderPushConstants),
    };
    const std::array shader_sources{
        shader_source_path("raster/particle_billboard.vert"),
        shader_source_path("raster/particle_billboard.frag"),
    };
    const auto shader_spec = vk::make_particle_billboard_shader_spec();
    auto render_state =
        render::make_render_state_desc(render::MaterialVariant::transparent,
                                       color_format,
                                       VK_FORMAT_UNDEFINED,
                                       "raster/particle_billboard.vert",
                                       "raster/particle_billboard.frag");
    render_state.depth_test_enabled = false;
    render_state.depth_write_enabled = false;
    render_state.color_blend_enabled = true;
    render_state.descriptor_layouts = {
        vk::object_handle(update_pipeline_.descriptor_set_layout())};
    render_state.push_constant_ranges = {render_push_constants};
    render_pipeline_ = pipeline_cache_->get_or_create(
        device_,
        vk::GraphicsPipelineCreateInfo{
            .color_format = color_format,
            .depth_format = VK_FORMAT_UNDEFINED,
            .render_state = std::move(render_state),
            .vertex_shader = vertex_shader_.handle(),
            .fragment_shader = fragment_shader_.handle(),
            .vertex_bindings = {},
            .vertex_attributes = {},
            .descriptor_set_layouts = descriptor_layouts,
            .push_constant_ranges = std::span{&render_push_constants, 1},
            .shader_interface = &shader_spec,
            .shader_sources = shader_sources,
            .shader_include_root =
                std::filesystem::path{LG_SOURCE_DIR} / "shaders",
            .debug_name = "GPU Particle Billboards",
            .depth_test_enabled = false,
        });
}

void ParticlePass::create_descriptor_set()
{
    const std::array pool_sizes{
        VkDescriptorPoolSize{
            .type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
            .descriptorCount = 1,
        },
    };
    descriptor_pool_ = vk::DescriptorPool{
        device_, pool_sizes, 1, "GPU Particle Descriptor Pool"};
    const std::array layouts{update_pipeline_.descriptor_set_layout()};
    descriptor_set_ = descriptor_pool_.allocate(layouts).front();
}

void ParticlePass::create_particle_buffer(
    const compute::ParticleSimSettings& settings)
{
    const auto desc = compute::make_particle_storage_desc(settings);
    particle_buffer_ = vk::Buffer{
        *allocator_,
        vk::BufferCreateInfo{
            .size = desc.byte_size,
            .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
            .memory_usage = VMA_MEMORY_USAGE_AUTO,
            .allocation_flags =
                VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                VMA_ALLOCATION_CREATE_MAPPED_BIT,
            .debug_name = "GPU Particle Storage Buffer",
        },
    };
    vk::write_storage_buffer_descriptor(device_,
                                        descriptor_set_,
                                        0,
                                        particle_buffer_.handle(),
                                        particle_buffer_.size());
}

void ParticlePass::reset_particles(const compute::ParticleSimSettings& settings)
{
    const auto clamped = compute::clamp_particle_sim_settings(settings);
    std::vector<compute::GpuParticle> particles{};
    particles.reserve(clamped.particle_count);
    for (std::uint32_t index = 0; index < clamped.particle_count; ++index) {
        particles.push_back(compute::make_reset_particle(index, clamped));
    }
    const std::span<const compute::GpuParticle> particle_span{particles.data(),
                                                              particles.size()};
    particle_buffer_.write(compute::as_storage_bytes(particle_span));
    current_settings_ = clamped;
}

void ParticlePass::emit_host_to_compute_barrier(
    VkCommandBuffer command_buffer) const
{
    const VkBufferMemoryBarrier2 buffer_barrier{
        .sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2,
        .pNext = nullptr,
        .srcStageMask = VK_PIPELINE_STAGE_2_HOST_BIT,
        .srcAccessMask = VK_ACCESS_2_HOST_WRITE_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
        .dstAccessMask = VK_ACCESS_2_SHADER_STORAGE_READ_BIT |
                         VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .buffer = particle_buffer_.handle(),
        .offset = 0,
        .size = particle_buffer_.size(),
    };
    const VkDependencyInfo dependency_info{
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
    vkCmdPipelineBarrier2(command_buffer, &dependency_info);
}

} // namespace lg::passes
