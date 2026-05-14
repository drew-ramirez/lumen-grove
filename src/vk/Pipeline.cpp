#include "vk/Pipeline.hpp"

#include "vk/DebugUtils.hpp"

#include <array>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>

namespace lg::vk {

GraphicsPipeline::GraphicsPipeline(VkDevice device,
                                   VkFormat color_format,
                                   VkShaderModule vertex_shader,
                                   VkShaderModule fragment_shader)
    : GraphicsPipeline{device,
                       GraphicsPipelineCreateInfo{
                           .color_format = color_format,
                           .depth_format = VK_FORMAT_UNDEFINED,
                           .vertex_shader = vertex_shader,
                           .fragment_shader = fragment_shader,
                           .vertex_bindings = {},
                           .vertex_attributes = {},
                           .descriptor_set_layouts = {},
                           .push_constant_ranges = {},
                           .debug_name = "Triangle",
                           .depth_test_enabled = false,
                       }}
{
}

GraphicsPipeline::GraphicsPipeline(
    VkDevice device, const GraphicsPipelineCreateInfo& create_info)
    : device_{device}
{
    if (create_info.shader_interface != nullptr &&
        !create_info.shader_sources.empty()) {
        require_shader_sources(*create_info.shader_interface,
                               create_info.shader_sources,
                               create_info.shader_include_root);
    }
    auto render_state = create_info.render_state;
    if (render_state.color_format == VK_FORMAT_UNDEFINED) {
        render_state.color_format = create_info.color_format;
    }
    if (render_state.depth_format == VK_FORMAT_UNDEFINED) {
        render_state.depth_format = create_info.depth_format;
    }
    if (create_info.depth_test_enabled) {
        render_state.depth_test_enabled = true;
        render_state.depth_write_enabled = true;
    }

    const VkPipelineLayoutCreateInfo layout_info{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .setLayoutCount = static_cast<std::uint32_t>(
            create_info.descriptor_set_layouts.size()),
        .pSetLayouts = create_info.descriptor_set_layouts.data(),
        .pushConstantRangeCount =
            static_cast<std::uint32_t>(create_info.push_constant_ranges.size()),
        .pPushConstantRanges = create_info.push_constant_ranges.data(),
    };
    if (vkCreatePipelineLayout(device_, &layout_info, nullptr, &layout_) !=
        VK_SUCCESS) {
        throw std::runtime_error("Failed to create graphics pipeline layout.");
    }

    const std::array<VkPipelineShaderStageCreateInfo, 2> shader_stages{
        VkPipelineShaderStageCreateInfo{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .stage = VK_SHADER_STAGE_VERTEX_BIT,
            .module = create_info.vertex_shader,
            .pName = "main",
            .pSpecializationInfo = nullptr,
        },
        VkPipelineShaderStageCreateInfo{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
            .module = create_info.fragment_shader,
            .pName = "main",
            .pSpecializationInfo = nullptr,
        },
    };
    const auto shader_stage_count =
        create_info.fragment_shader == VK_NULL_HANDLE ? 1U : 2U;

    const VkPipelineVertexInputStateCreateInfo vertex_input{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .vertexBindingDescriptionCount =
            static_cast<std::uint32_t>(create_info.vertex_bindings.size()),
        .pVertexBindingDescriptions = create_info.vertex_bindings.data(),
        .vertexAttributeDescriptionCount =
            static_cast<std::uint32_t>(create_info.vertex_attributes.size()),
        .pVertexAttributeDescriptions = create_info.vertex_attributes.data(),
    };
    const VkPipelineInputAssemblyStateCreateInfo input_assembly{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .topology = render_state.topology,
        .primitiveRestartEnable = VK_FALSE,
    };
    const VkPipelineViewportStateCreateInfo viewport_state{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .viewportCount = 1,
        .pViewports = nullptr,
        .scissorCount = 1,
        .pScissors = nullptr,
    };
    const VkPipelineRasterizationStateCreateInfo rasterization{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .depthClampEnable = VK_FALSE,
        .rasterizerDiscardEnable = VK_FALSE,
        .polygonMode = VK_POLYGON_MODE_FILL,
        .cullMode = render_state.cull_mode,
        .frontFace = render_state.front_face,
        .depthBiasEnable = VK_FALSE,
        .depthBiasConstantFactor = 0.0F,
        .depthBiasClamp = 0.0F,
        .depthBiasSlopeFactor = 0.0F,
        .lineWidth = 1.0F,
    };
    const VkPipelineMultisampleStateCreateInfo multisample{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
        .sampleShadingEnable = VK_FALSE,
        .minSampleShading = 1.0F,
        .pSampleMask = nullptr,
        .alphaToCoverageEnable = VK_FALSE,
        .alphaToOneEnable = VK_FALSE,
    };
    const VkPipelineDepthStencilStateCreateInfo depth_stencil{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .depthTestEnable = render_state.depth_test_enabled ? VK_TRUE : VK_FALSE,
        .depthWriteEnable =
            render_state.depth_write_enabled ? VK_TRUE : VK_FALSE,
        .depthCompareOp = render_state.depth_compare_op,
        .depthBoundsTestEnable = VK_FALSE,
        .stencilTestEnable = VK_FALSE,
        .front = VkStencilOpState{},
        .back = VkStencilOpState{},
        .minDepthBounds = 0.0F,
        .maxDepthBounds = 1.0F,
    };
    const VkPipelineColorBlendAttachmentState color_blend_attachment{
        .blendEnable = render_state.color_blend_enabled ? VK_TRUE : VK_FALSE,
        .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
        .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .colorBlendOp = VK_BLEND_OP_ADD,
        .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
        .dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .alphaBlendOp = VK_BLEND_OP_ADD,
        .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                          VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
    };
    const VkPipelineColorBlendStateCreateInfo color_blend{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .logicOpEnable = VK_FALSE,
        .logicOp = VK_LOGIC_OP_COPY,
        .attachmentCount =
            render_state.color_format == VK_FORMAT_UNDEFINED ? 0U : 1U,
        .pAttachments = render_state.color_format == VK_FORMAT_UNDEFINED
                            ? nullptr
                            : &color_blend_attachment,
        .blendConstants = {0.0F, 0.0F, 0.0F, 0.0F},
    };
    const VkPipelineDynamicStateCreateInfo dynamic_state{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .dynamicStateCount =
            static_cast<std::uint32_t>(render_state.dynamic_states.size()),
        .pDynamicStates = render_state.dynamic_states.data(),
    };
    const VkPipelineRenderingCreateInfo rendering_info{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
        .pNext = nullptr,
        .viewMask = 0,
        .colorAttachmentCount =
            render_state.color_format == VK_FORMAT_UNDEFINED ? 0U : 1U,
        .pColorAttachmentFormats =
            render_state.color_format == VK_FORMAT_UNDEFINED
                ? nullptr
                : &render_state.color_format,
        .depthAttachmentFormat = render_state.depth_format,
        .stencilAttachmentFormat = VK_FORMAT_UNDEFINED,
    };
    const VkGraphicsPipelineCreateInfo pipeline_info{
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .pNext = &rendering_info,
        .flags = 0,
        .stageCount = shader_stage_count,
        .pStages = shader_stages.data(),
        .pVertexInputState = &vertex_input,
        .pInputAssemblyState = &input_assembly,
        .pTessellationState = nullptr,
        .pViewportState = &viewport_state,
        .pRasterizationState = &rasterization,
        .pMultisampleState = &multisample,
        .pDepthStencilState = render_state.depth_format == VK_FORMAT_UNDEFINED
                                  ? nullptr
                                  : &depth_stencil,
        .pColorBlendState = &color_blend,
        .pDynamicState = &dynamic_state,
        .layout = layout_,
        .renderPass = VK_NULL_HANDLE,
        .subpass = 0,
        .basePipelineHandle = VK_NULL_HANDLE,
        .basePipelineIndex = -1,
    };
    if (vkCreateGraphicsPipelines(
            device_, VK_NULL_HANDLE, 1, &pipeline_info, nullptr, &pipeline_) !=
        VK_SUCCESS) {
        throw std::runtime_error("Failed to create graphics pipeline.");
    }

    const std::string debug_name{create_info.debug_name};
    set_object_name(device_,
                    VK_OBJECT_TYPE_PIPELINE_LAYOUT,
                    object_handle(layout_),
                    debug_name + " Pipeline Layout");
    set_object_name(device_,
                    VK_OBJECT_TYPE_PIPELINE,
                    object_handle(pipeline_),
                    debug_name + " Pipeline");
}

GraphicsPipeline::~GraphicsPipeline()
{
    destroy();
}

GraphicsPipeline::GraphicsPipeline(GraphicsPipeline&& other) noexcept
    : device_{std::exchange(other.device_, VK_NULL_HANDLE)},
      layout_{std::exchange(other.layout_, VK_NULL_HANDLE)},
      pipeline_{std::exchange(other.pipeline_, VK_NULL_HANDLE)}
{
}

GraphicsPipeline& GraphicsPipeline::operator=(GraphicsPipeline&& other) noexcept
{
    if (this != &other) {
        destroy();
        device_ = std::exchange(other.device_, VK_NULL_HANDLE);
        layout_ = std::exchange(other.layout_, VK_NULL_HANDLE);
        pipeline_ = std::exchange(other.pipeline_, VK_NULL_HANDLE);
    }
    return *this;
}

void GraphicsPipeline::destroy() noexcept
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

} // namespace lg::vk
