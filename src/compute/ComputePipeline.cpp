#include "compute/ComputePipeline.hpp"

#include "vk/DebugUtils.hpp"

#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace lg::compute {
namespace {

void check_vk(VkResult result, const char* message)
{
    if (result != VK_SUCCESS) {
        throw std::runtime_error(message);
    }
}

} // namespace

ComputePipeline::ComputePipeline(const ComputePipelineCreateInfo& create_info)
    : device_{create_info.device}
{
    if (device_ == VK_NULL_HANDLE) {
        throw std::runtime_error(
            "Cannot create compute pipeline without a device.");
    }
    shader_ = vk::ShaderModule{device_, create_info.shader_path};
    if (create_info.shader_interface != nullptr) {
        const auto reflection =
            vk::reflect_shader_interface(shader_.spirv_words());
        if (reflection.stage != VK_SHADER_STAGE_COMPUTE_BIT) {
            throw std::runtime_error(
                "Wrong shader stage for compute pipeline: " +
                create_info.shader_path.string());
        }
        vk::require_shader_interface(*create_info.shader_interface,
                                     std::span{&reflection, 1});
    }

    std::vector<VkDescriptorSetLayout> set_layouts{};
    if (!create_info.descriptor_bindings.empty()) {
        descriptor_layout_ = vk::DescriptorSetLayout{
            device_, create_info.descriptor_bindings, create_info.debug_name};
        set_layouts.push_back(descriptor_layout_.handle());
    }

    const VkPipelineLayoutCreateInfo layout_info{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .setLayoutCount = static_cast<std::uint32_t>(set_layouts.size()),
        .pSetLayouts = set_layouts.data(),
        .pushConstantRangeCount =
            static_cast<std::uint32_t>(create_info.push_constant_ranges.size()),
        .pPushConstantRanges = create_info.push_constant_ranges.data(),
    };
    check_vk(vkCreatePipelineLayout(device_, &layout_info, nullptr, &layout_),
             "Failed to create compute pipeline layout.");

    const VkPipelineShaderStageCreateInfo shader_stage{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .stage = VK_SHADER_STAGE_COMPUTE_BIT,
        .module = shader_.handle(),
        .pName = "main",
        .pSpecializationInfo = nullptr,
    };
    const VkComputePipelineCreateInfo pipeline_info{
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .stage = shader_stage,
        .layout = layout_,
        .basePipelineHandle = VK_NULL_HANDLE,
        .basePipelineIndex = -1,
    };
    check_vk(vkCreateComputePipelines(device_,
                                      create_info.pipeline_cache,
                                      1,
                                      &pipeline_info,
                                      nullptr,
                                      &pipeline_),
             "Failed to create compute pipeline.");

    const std::string debug_name{create_info.debug_name};
    vk::set_object_name(device_,
                        VK_OBJECT_TYPE_PIPELINE_LAYOUT,
                        vk::object_handle(layout_),
                        debug_name + " Pipeline Layout");
    vk::set_object_name(device_,
                        VK_OBJECT_TYPE_PIPELINE,
                        vk::object_handle(pipeline_),
                        debug_name + " Pipeline");
}

ComputePipeline::~ComputePipeline()
{
    destroy();
}

ComputePipeline::ComputePipeline(ComputePipeline&& other) noexcept
    : device_{std::exchange(other.device_, VK_NULL_HANDLE)},
      shader_{std::move(other.shader_)},
      descriptor_layout_{std::move(other.descriptor_layout_)},
      layout_{std::exchange(other.layout_, VK_NULL_HANDLE)},
      pipeline_{std::exchange(other.pipeline_, VK_NULL_HANDLE)}
{
}

ComputePipeline& ComputePipeline::operator=(ComputePipeline&& other) noexcept
{
    if (this != &other) {
        destroy();
        device_ = std::exchange(other.device_, VK_NULL_HANDLE);
        shader_ = std::move(other.shader_);
        descriptor_layout_ = std::move(other.descriptor_layout_);
        layout_ = std::exchange(other.layout_, VK_NULL_HANDLE);
        pipeline_ = std::exchange(other.pipeline_, VK_NULL_HANDLE);
    }
    return *this;
}

void ComputePipeline::bind(VkCommandBuffer command_buffer) const noexcept
{
    vkCmdBindPipeline(
        command_buffer, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline_);
}

void ComputePipeline::destroy() noexcept
{
    if (pipeline_ != VK_NULL_HANDLE) {
        vkDestroyPipeline(device_, pipeline_, nullptr);
        pipeline_ = VK_NULL_HANDLE;
    }
    if (layout_ != VK_NULL_HANDLE) {
        vkDestroyPipelineLayout(device_, layout_, nullptr);
        layout_ = VK_NULL_HANDLE;
    }
}

} // namespace lg::compute
