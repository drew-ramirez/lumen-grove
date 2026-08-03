#include "passes/PathTracePass.hpp"

#include "vk/DebugUtils.hpp"
#include "vk/Device.hpp"
#include "vk/Image.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <stdexcept>
#include <utility>

namespace lg::passes {
namespace {

struct DenoisePushConstants {
    std::int32_t radius{1};
};

static_assert(sizeof(DenoisePushConstants) == 4);
static_assert(sizeof(rt::PathTraceUniforms) == 32);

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

PathTracePass::PathTracePass(const vk::Device& device,
                             const vk::Allocator& allocator,
                             VkExtent2D extent)
    : device_{device.logical_device()},
      physical_device_{device.physical_device()}, allocator_{&allocator}
{
    if (!format_supports_storage_image(physical_device_, format_)) {
        throw std::runtime_error(
            "Path tracing requires RGBA16F storage image support.");
    }

    create_sampler();
    create_resources(extent);
    create_pipelines();
    create_descriptor_sets();
    update_descriptor_sets();
}

PathTracePass::~PathTracePass()
{
    destroy_sampler();
}

PathTracePass::PathTracePass(PathTracePass&& other) noexcept
    : device_{std::exchange(other.device_, VK_NULL_HANDLE)},
      physical_device_{std::exchange(other.physical_device_, VK_NULL_HANDLE)},
      allocator_{std::exchange(other.allocator_, nullptr)},
      format_{std::exchange(other.format_, VK_FORMAT_UNDEFINED)},
      stats_{std::exchange(other.stats_, compute::ComputeImageStats{})},
      raw_radiance_{std::move(other.raw_radiance_)},
      denoised_radiance_{std::move(other.denoised_radiance_)},
      sampler_{std::exchange(other.sampler_, VK_NULL_HANDLE)},
      path_trace_pipeline_{std::move(other.path_trace_pipeline_)},
      denoise_pipeline_{std::move(other.denoise_pipeline_)},
      descriptor_pool_{std::move(other.descriptor_pool_)},
      path_trace_set_{std::exchange(other.path_trace_set_, VK_NULL_HANDLE)},
      denoise_set_{std::exchange(other.denoise_set_, VK_NULL_HANDLE)}
{
}

PathTracePass& PathTracePass::operator=(PathTracePass&& other) noexcept
{
    if (this != &other) {
        destroy_sampler();
        device_ = std::exchange(other.device_, VK_NULL_HANDLE);
        physical_device_ =
            std::exchange(other.physical_device_, VK_NULL_HANDLE);
        allocator_ = std::exchange(other.allocator_, nullptr);
        format_ = std::exchange(other.format_, VK_FORMAT_UNDEFINED);
        stats_ = std::exchange(other.stats_, compute::ComputeImageStats{});
        raw_radiance_ = std::move(other.raw_radiance_);
        denoised_radiance_ = std::move(other.denoised_radiance_);
        sampler_ = std::exchange(other.sampler_, VK_NULL_HANDLE);
        path_trace_pipeline_ = std::move(other.path_trace_pipeline_);
        denoise_pipeline_ = std::move(other.denoise_pipeline_);
        descriptor_pool_ = std::move(other.descriptor_pool_);
        path_trace_set_ = std::exchange(other.path_trace_set_, VK_NULL_HANDLE);
        denoise_set_ = std::exchange(other.denoise_set_, VK_NULL_HANDLE);
    }
    return *this;
}

void PathTracePass::recreate(VkExtent2D extent)
{
    create_resources(extent);
    update_descriptor_sets();
}

void PathTracePass::record(VkCommandBuffer command_buffer,
                           const rt::PathTraceSettings& settings) const
{
    if (!settings.enabled) {
        return;
    }

    path_trace_pipeline_.bind(command_buffer);
    vkCmdBindDescriptorSets(command_buffer,
                            VK_PIPELINE_BIND_POINT_COMPUTE,
                            path_trace_pipeline_.layout(),
                            0,
                            1,
                            &path_trace_set_,
                            0,
                            nullptr);
    const rt::PathTraceUniforms push_constants{
        .frame_index = settings.frame_index,
        .accumulated_samples = settings.accumulated_samples,
        .max_bounces = settings.max_bounces,
        .rng_seed = settings.rng_seed == 0U ? 1U : settings.rng_seed,
        .debug_mode = static_cast<std::uint32_t>(settings.debug_mode),
        .direct_light_sampling = settings.direct_light_sampling ? 1U : 0U,
        .multiple_importance_sampling =
            settings.multiple_importance_sampling ? 1U : 0U,
    };
    vkCmdPushConstants(command_buffer,
                       path_trace_pipeline_.layout(),
                       VK_SHADER_STAGE_COMPUTE_BIT,
                       0,
                       sizeof(rt::PathTraceUniforms),
                       &push_constants);
    vkCmdDispatch(
        command_buffer, stats_.groups.x, stats_.groups.y, stats_.groups.z);

    if (!settings.denoise_enabled) {
        return;
    }

    vk::transition_color_image(command_buffer,
                               raw_radiance_.handle(),
                               VK_IMAGE_LAYOUT_GENERAL,
                               VK_IMAGE_LAYOUT_GENERAL,
                               VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                               VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
                               VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                               VK_ACCESS_2_SHADER_STORAGE_READ_BIT);

    denoise_pipeline_.bind(command_buffer);
    vkCmdBindDescriptorSets(command_buffer,
                            VK_PIPELINE_BIND_POINT_COMPUTE,
                            denoise_pipeline_.layout(),
                            0,
                            1,
                            &denoise_set_,
                            0,
                            nullptr);
    const DenoisePushConstants denoise_push{
        .radius = static_cast<std::int32_t>(
            std::clamp(settings.denoise_radius, 0U, 8U)),
    };
    vkCmdPushConstants(command_buffer,
                       denoise_pipeline_.layout(),
                       VK_SHADER_STAGE_COMPUTE_BIT,
                       0,
                       sizeof(DenoisePushConstants),
                       &denoise_push);
    vkCmdDispatch(
        command_buffer, stats_.groups.x, stats_.groups.y, stats_.groups.z);
}

void PathTracePass::create_sampler()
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
             "Failed to create path trace sampler.");
    vk::set_object_name(device_,
                        VK_OBJECT_TYPE_SAMPLER,
                        vk::object_handle(sampler_),
                        "Path Trace Sampler");
}

void PathTracePass::destroy_sampler() noexcept
{
    if (sampler_ != VK_NULL_HANDLE) {
        vkDestroySampler(device_, sampler_, nullptr);
        sampler_ = VK_NULL_HANDLE;
    }
}

void PathTracePass::create_resources(VkExtent2D extent)
{
    stats_ = compute::make_compute_image_stats(
        extent,
        format_,
        format_supports_storage_image(physical_device_, format_));
    raw_radiance_ = vk::Image{
        *allocator_,
        vk::ImageCreateInfo{
            .extent = stats_.extent,
            .format = format_,
            .usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
            .aspect = VK_IMAGE_ASPECT_COLOR_BIT,
            .memory_usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
            .debug_name = "Path Trace Raw Radiance",
        },
    };
    denoised_radiance_ = vk::Image{
        *allocator_,
        vk::ImageCreateInfo{
            .extent = stats_.extent,
            .format = format_,
            .usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
            .aspect = VK_IMAGE_ASPECT_COLOR_BIT,
            .memory_usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
            .debug_name = "Path Trace Denoised Radiance",
        },
    };
}

void PathTracePass::create_pipelines()
{
    const VkDescriptorSetLayoutBinding raw_binding{
        .binding = 0,
        .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
        .pImmutableSamplers = nullptr,
    };
    const VkPushConstantRange path_push{
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
        .offset = 0,
        .size = sizeof(rt::PathTraceUniforms),
    };
    const auto path_spec = vk::make_path_trace_shader_spec();
    path_trace_pipeline_ =
        compute::ComputePipeline{compute::ComputePipelineCreateInfo{
            .device = device_,
            .shader_path = shader_path("compute/pathtrace_spheres.comp.spv"),
            .shader_source_path =
                shader_source_path("compute/pathtrace_spheres.comp"),
            .shader_include_root =
                std::filesystem::path{LG_SOURCE_DIR} / "shaders",
            .descriptor_bindings = std::span{&raw_binding, 1},
            .push_constant_ranges = std::span{&path_push, 1},
            .shader_interface = &path_spec,
            .debug_name = "Compute Path Trace",
        }};

    const std::array denoise_bindings{
        raw_binding,
        VkDescriptorSetLayoutBinding{
            .binding = 1,
            .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
            .descriptorCount = 1,
            .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
            .pImmutableSamplers = nullptr,
        },
    };
    const VkPushConstantRange denoise_push{
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
        .offset = 0,
        .size = sizeof(DenoisePushConstants),
    };
    const auto denoise_spec = vk::make_atrous_denoise_shader_spec();
    denoise_pipeline_ =
        compute::ComputePipeline{compute::ComputePipelineCreateInfo{
            .device = device_,
            .shader_path = shader_path("post/atrous_denoise.comp.spv"),
            .shader_source_path =
                shader_source_path("post/atrous_denoise.comp"),
            .shader_include_root =
                std::filesystem::path{LG_SOURCE_DIR} / "shaders",
            .descriptor_bindings = denoise_bindings,
            .push_constant_ranges = std::span{&denoise_push, 1},
            .shader_interface = &denoise_spec,
            .debug_name = "Path Trace Denoise",
        }};
}

void PathTracePass::create_descriptor_sets()
{
    const std::array pool_sizes{
        VkDescriptorPoolSize{
            .type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
            .descriptorCount = 3,
        },
    };
    descriptor_pool_ = vk::DescriptorPool{
        device_, pool_sizes, 2, "Path Trace Descriptor Pool"};
    const std::array layouts{path_trace_pipeline_.descriptor_set_layout(),
                             denoise_pipeline_.descriptor_set_layout()};
    const auto sets = descriptor_pool_.allocate(layouts);
    path_trace_set_ = sets[0];
    denoise_set_ = sets[1];
}

void PathTracePass::update_descriptor_sets()
{
    vk::write_storage_image_descriptor(device_,
                                       path_trace_set_,
                                       0,
                                       raw_radiance_.view(),
                                       VK_IMAGE_LAYOUT_GENERAL);
    vk::write_storage_image_descriptor(device_,
                                       denoise_set_,
                                       0,
                                       raw_radiance_.view(),
                                       VK_IMAGE_LAYOUT_GENERAL);
    vk::write_storage_image_descriptor(device_,
                                       denoise_set_,
                                       1,
                                       denoised_radiance_.view(),
                                       VK_IMAGE_LAYOUT_GENERAL);
}

} // namespace lg::passes
