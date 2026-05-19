#include "passes/ComputeImagePass.hpp"

#include "render/DescriptorModel.hpp"
#include "vk/DebugUtils.hpp"
#include "vk/Device.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <stdexcept>
#include <utility>

namespace lg::passes {
namespace {

struct ComputeImagePushConstants {
    std::uint32_t width{1U};
    std::uint32_t height{1U};
    float time_seconds{0.0F};
    std::uint32_t mode{0U};
};

static_assert(sizeof(ComputeImagePushConstants) == 16);

std::filesystem::path shader_path(const char* relative_path)
{
    return std::filesystem::path{LG_SHADER_DIR} / relative_path;
}

std::filesystem::path shader_source_path(const char* relative_path)
{
    return std::filesystem::path{LG_SOURCE_DIR} / "shaders" / relative_path;
}

void check_vk(VkResult result, const char* message)
{
    if (result != VK_SUCCESS) {
        throw std::runtime_error(message);
    }
}

[[nodiscard]] bool format_supports_storage_image(VkPhysicalDevice device,
                                                 VkFormat format)
{
    VkFormatProperties properties{};
    vkGetPhysicalDeviceFormatProperties(device, format, &properties);
    return (properties.optimalTilingFeatures &
            VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT) != 0U;
}

} // namespace

ComputeImagePass::ComputeImagePass(const vk::Device& device,
                                   const vk::Allocator& allocator,
                                   VkExtent2D extent)
    : device_{device.logical_device()},
      physical_device_{device.physical_device()}, allocator_{&allocator}
{
    if (!format_supports_storage_image(physical_device_, format_)) {
        throw std::runtime_error(
            "VK_FORMAT_R16G16B16A16_SFLOAT does not support storage images.");
    }

    create_sampler();
    create_resources(extent);
    create_pipeline();
    create_descriptor_set();
    update_descriptor_set();
}

ComputeImagePass::~ComputeImagePass()
{
    destroy_sampler();
}

ComputeImagePass::ComputeImagePass(ComputeImagePass&& other) noexcept
    : device_{std::exchange(other.device_, VK_NULL_HANDLE)},
      physical_device_{std::exchange(other.physical_device_, VK_NULL_HANDLE)},
      allocator_{std::exchange(other.allocator_, nullptr)},
      format_{std::exchange(other.format_, VK_FORMAT_UNDEFINED)},
      stats_{std::exchange(other.stats_, compute::ComputeImageStats{})},
      output_image_{std::move(other.output_image_)},
      sampler_{std::exchange(other.sampler_, VK_NULL_HANDLE)},
      pipeline_{std::move(other.pipeline_)},
      descriptor_pool_{std::move(other.descriptor_pool_)},
      descriptor_set_{std::exchange(other.descriptor_set_, VK_NULL_HANDLE)}
{
}

ComputeImagePass& ComputeImagePass::operator=(ComputeImagePass&& other) noexcept
{
    if (this != &other) {
        destroy_sampler();
        device_ = std::exchange(other.device_, VK_NULL_HANDLE);
        physical_device_ =
            std::exchange(other.physical_device_, VK_NULL_HANDLE);
        allocator_ = std::exchange(other.allocator_, nullptr);
        format_ = std::exchange(other.format_, VK_FORMAT_UNDEFINED);
        stats_ = std::exchange(other.stats_, compute::ComputeImageStats{});
        output_image_ = std::move(other.output_image_);
        sampler_ = std::exchange(other.sampler_, VK_NULL_HANDLE);
        pipeline_ = std::move(other.pipeline_);
        descriptor_pool_ = std::move(other.descriptor_pool_);
        descriptor_set_ = std::exchange(other.descriptor_set_, VK_NULL_HANDLE);
    }
    return *this;
}

void ComputeImagePass::recreate(VkExtent2D extent)
{
    create_resources(extent);
    update_descriptor_set();
}

void ComputeImagePass::record(
    VkCommandBuffer command_buffer,
    double elapsed_seconds,
    const compute::ComputeImageSettings& settings) const
{
    if (!settings.enabled) {
        return;
    }
    pipeline_.bind(command_buffer);
    vkCmdBindDescriptorSets(command_buffer,
                            VK_PIPELINE_BIND_POINT_COMPUTE,
                            pipeline_.layout(),
                            0,
                            1,
                            &descriptor_set_,
                            0,
                            nullptr);
    const ComputeImagePushConstants push_constants{
        .width = stats_.extent.width,
        .height = stats_.extent.height,
        .time_seconds = static_cast<float>(elapsed_seconds),
        .mode = settings.debug_mode,
    };
    vkCmdPushConstants(command_buffer,
                       pipeline_.layout(),
                       VK_SHADER_STAGE_COMPUTE_BIT,
                       0,
                       sizeof(ComputeImagePushConstants),
                       &push_constants);
    vkCmdDispatch(
        command_buffer, stats_.groups.x, stats_.groups.y, stats_.groups.z);
}

void ComputeImagePass::create_sampler()
{
    const VkSamplerCreateInfo create_info{
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .magFilter = VK_FILTER_LINEAR,
        .minFilter = VK_FILTER_LINEAR,
        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .mipLodBias = 0.0F,
        .anisotropyEnable = VK_FALSE,
        .maxAnisotropy = 1.0F,
        .compareEnable = VK_FALSE,
        .compareOp = VK_COMPARE_OP_ALWAYS,
        .minLod = 0.0F,
        .maxLod = 1.0F,
        .borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK,
        .unnormalizedCoordinates = VK_FALSE,
    };
    check_vk(vkCreateSampler(device_, &create_info, nullptr, &sampler_),
             "Failed to create compute image sampler.");
    vk::set_object_name(device_,
                        VK_OBJECT_TYPE_SAMPLER,
                        vk::object_handle(sampler_),
                        "Compute Image Sampler");
}

void ComputeImagePass::destroy_sampler() noexcept
{
    if (sampler_ != VK_NULL_HANDLE) {
        vkDestroySampler(device_, sampler_, nullptr);
        sampler_ = VK_NULL_HANDLE;
    }
}

void ComputeImagePass::create_resources(VkExtent2D extent)
{
    const bool supported =
        format_supports_storage_image(physical_device_, format_);
    stats_ = compute::make_compute_image_stats(extent, format_, supported);
    output_image_ = vk::Image{
        *allocator_,
        vk::ImageCreateInfo{
            .extent = stats_.extent,
            .format = format_,
            .usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
            .aspect = VK_IMAGE_ASPECT_COLOR_BIT,
            .memory_usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
            .debug_name = "Compute First Image Output",
        },
    };
}

void ComputeImagePass::create_pipeline()
{
    const VkDescriptorSetLayoutBinding image_binding{
        .binding = 0,
        .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
        .pImmutableSamplers = nullptr,
    };
    const std::array bindings{image_binding};
    const VkPushConstantRange push_constants{
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
        .offset = 0,
        .size = sizeof(ComputeImagePushConstants),
    };
    const auto shader_spec = vk::make_compute_image_shader_spec();
    pipeline_ = compute::ComputePipeline{compute::ComputePipelineCreateInfo{
        .device = device_,
        .shader_path = shader_path("compute/first_image.comp.spv"),
        .shader_source_path = shader_source_path("compute/first_image.comp"),
        .shader_include_root = std::filesystem::path{LG_SOURCE_DIR} / "shaders",
        .descriptor_bindings = bindings,
        .push_constant_ranges = std::span{&push_constants, 1},
        .shader_interface = &shader_spec,
        .debug_name = "First Compute Image",
    }};
}

void ComputeImagePass::create_descriptor_set()
{
    const std::array pool_sizes{
        VkDescriptorPoolSize{
            .type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
            .descriptorCount = 1,
        },
    };
    descriptor_pool_ = vk::DescriptorPool{
        device_, pool_sizes, 1, "Compute Image Descriptor Pool"};
    const std::array layouts{pipeline_.descriptor_set_layout()};
    descriptor_set_ = descriptor_pool_.allocate(layouts).front();
}

void ComputeImagePass::update_descriptor_set()
{
    vk::write_storage_image_descriptor(device_,
                                       descriptor_set_,
                                       0,
                                       output_image_.view(),
                                       VK_IMAGE_LAYOUT_GENERAL);
}

} // namespace lg::passes
