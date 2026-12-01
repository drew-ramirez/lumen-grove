#include "render/EnvironmentLighting.hpp"

#include "render/IblBake.hpp"
#include "vk/Device.hpp"
#include "vk/UploadContext.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

#include <glm/gtc/packing.hpp>

namespace lg::render {
namespace {

constexpr auto float_cube_format = VK_FORMAT_R16G16B16A16_SFLOAT;
constexpr auto brdf_format = VK_FORMAT_R16G16_SFLOAT;
constexpr auto cube_layers =
    static_cast<std::uint32_t>(assets::cubemap_face_count);

[[nodiscard]] vk::Image create_texture(const vk::Allocator& allocator,
                                       const vk::Device& device,
                                       std::uint32_t size,
                                       VkFormat format,
                                       std::uint32_t levels,
                                       std::uint32_t layers,
                                       std::string_view name)
{
    VkFormatProperties properties{};
    vkGetPhysicalDeviceFormatProperties(
        device.physical_device(), format, &properties);
    constexpr VkFormatFeatureFlags required =
        VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT |
        VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT |
        VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
    if ((properties.optimalTilingFeatures & required) != required) {
        throw std::runtime_error(
            "Required floating-point IBL texture format is unsupported.");
    }
    const bool cube = layers == cube_layers;
    return vk::Image{
        allocator,
        vk::ImageCreateInfo{
            .extent = {size, size},
            .format = format,
            .usage =
                VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
            .aspect = VK_IMAGE_ASPECT_COLOR_BIT,
            .mip_levels = levels,
            .array_layers = layers,
            .flags = cube ? VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT
                          : VkImageCreateFlags{0},
            .view_type = cube ? VK_IMAGE_VIEW_TYPE_CUBE : VK_IMAGE_VIEW_TYPE_2D,
            .debug_name = name,
        }};
}

[[nodiscard]] VkBufferImageCopy copy_region(std::uint32_t size,
                                            std::uint32_t mip,
                                            std::uint32_t layers,
                                            VkDeviceSize offset)
{
    return VkBufferImageCopy{
        .bufferOffset = offset,
        .bufferRowLength = 0,
        .bufferImageHeight = 0,
        .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, mip, 0, layers},
        .imageOffset = {},
        .imageExtent = {size, size, 1},
    };
}

void upload_texture(const vk::Allocator& allocator,
                    vk::Image& image,
                    std::uint32_t layers,
                    std::span<const std::uint16_t> pixels,
                    std::span<VkBufferImageCopy> regions)
{
    auto& uploads = allocator.uploads();
    const auto serial = uploads.submit(
        std::as_bytes(pixels),
        [&](VkCommandBuffer command, VkBuffer source, VkDeviceSize offset) {
            vk::transition_color_image(command,
                                       image.handle(),
                                       VK_IMAGE_LAYOUT_UNDEFINED,
                                       VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                       VK_PIPELINE_STAGE_2_NONE,
                                       VK_ACCESS_2_NONE,
                                       VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                                       VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                       0,
                                       image.mip_levels(),
                                       0,
                                       layers);
            for (auto& region : regions) {
                region.bufferOffset += offset;
            }
            vkCmdCopyBufferToImage(command,
                                   source,
                                   image.handle(),
                                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                   static_cast<std::uint32_t>(regions.size()),
                                   regions.data());
            vk::transition_color_image(command,
                                       image.handle(),
                                       VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                       VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                                       VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                                       VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                       VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                                       VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                                       0,
                                       image.mip_levels(),
                                       0,
                                       layers);
        });
    image.mark_uploaded(uploads, serial);
}

void upload_cubemap(const vk::Allocator& allocator,
                    vk::Image& image,
                    std::span<const LinearCubemapLevel> levels)
{
    std::vector<std::uint16_t> pixels;
    std::vector<VkBufferImageCopy> copies;
    for (std::uint32_t mip = 0; mip < levels.size(); ++mip) {
        const auto& level = levels[mip];
        copies.push_back(copy_region(level.size,
                                     mip,
                                     cube_layers,
                                     pixels.size() * sizeof(std::uint16_t)));
        pixels.reserve(pixels.size() + level.texels.size() * 4);
        for (const auto& color : level.texels) {
            pixels.push_back(glm::packHalf1x16(color.r));
            pixels.push_back(glm::packHalf1x16(color.g));
            pixels.push_back(glm::packHalf1x16(color.b));
            pixels.push_back(glm::packHalf1x16(1.0F));
        }
    }
    upload_texture(allocator, image, cube_layers, pixels, copies);
}

} // namespace

EnvironmentLighting::EnvironmentLighting(const vk::Allocator& allocator,
                                         const vk::Device& device,
                                         const assets::CubemapImageData& source)
    : device_{device.logical_device()},
      irradiance_{create_texture(allocator,
                                 device,
                                 ibl_irradiance_size,
                                 float_cube_format,
                                 1,
                                 cube_layers,
                                 "Diffuse irradiance")},
      prefiltered_{create_texture(allocator,
                                  device,
                                  ibl_prefilter_size,
                                  float_cube_format,
                                  std::bit_width(ibl_prefilter_size),
                                  cube_layers,
                                  "GGX prefiltered environment")},
      brdf_lut_{create_texture(allocator,
                               device,
                               ibl_brdf_lut_size,
                               brdf_format,
                               1,
                               1,
                               "GGX BRDF integration")}
{
    const auto cubemaps = bake_ibl_cubemaps(source);
    upload_cubemap(allocator, irradiance_, std::span{&cubemaps.irradiance, 1});
    upload_cubemap(allocator, prefiltered_, cubemaps.prefiltered);

    const auto lut = bake_ggx_brdf_lut(ibl_brdf_lut_size);
    std::vector<std::uint16_t> pixels;
    pixels.reserve(lut.size() * 2);
    for (const auto& texel : lut) {
        pixels.push_back(glm::packHalf1x16(texel.x));
        pixels.push_back(glm::packHalf1x16(texel.y));
    }
    auto copies = std::array{copy_region(ibl_brdf_lut_size, 0, 1, 0)};
    upload_texture(allocator, brdf_lut_, 1, pixels, copies);

    const VkSamplerCreateInfo create_info{
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .magFilter = VK_FILTER_LINEAR,
        .minFilter = VK_FILTER_LINEAR,
        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .mipLodBias = 0.0F,
        .anisotropyEnable = VK_FALSE,
        .maxAnisotropy = 1.0F,
        .compareEnable = VK_FALSE,
        .compareOp = VK_COMPARE_OP_ALWAYS,
        .minLod = 0.0F,
        .maxLod = VK_LOD_CLAMP_NONE,
        .borderColor = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK,
        .unnormalizedCoordinates = VK_FALSE,
    };
    if (vkCreateSampler(device_, &create_info, nullptr, &sampler_) !=
        VK_SUCCESS) {
        throw std::runtime_error("Failed to create IBL sampler.");
    }
}

EnvironmentLighting::~EnvironmentLighting()
{
    if (sampler_ != VK_NULL_HANDLE) {
        vkDestroySampler(device_, sampler_, nullptr);
    }
}

} // namespace lg::render
