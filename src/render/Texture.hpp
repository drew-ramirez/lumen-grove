#pragma once

#include "assets/ImageLoader.hpp"
#include "vk/Image.hpp"

#include <volk.h>

#include <cstdint>
#include <string_view>

namespace lg::vk {
class Allocator;
class Device;
} // namespace lg::vk

namespace lg::render {

enum class TextureColorSpace {
    srgb,
    linear,
};

[[nodiscard]] VkFormat
texture_format_for_color_space(TextureColorSpace color_space) noexcept;

class Texture {
  public:
    Texture() = default;
    Texture(const vk::Allocator& allocator,
            const vk::Device& device,
            const assets::ImageData& image,
            std::string_view debug_name,
            TextureColorSpace color_space = TextureColorSpace::srgb);
    ~Texture();

    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;
    Texture(Texture&& other) noexcept;
    Texture& operator=(Texture&& other) noexcept;

    [[nodiscard]] VkImageView image_view() const noexcept
    {
        return image_.view();
    }
    [[nodiscard]] VkSampler sampler() const noexcept
    {
        return sampler_;
    }
    [[nodiscard]] std::uint32_t mip_levels() const noexcept
    {
        return image_.mip_levels();
    }
    [[nodiscard]] VkImageLayout descriptor_layout() const noexcept
    {
        return VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    }
    [[nodiscard]] VkFormat format() const noexcept
    {
        return format_;
    }

  private:
    void destroy_sampler() noexcept;

    VkDevice device_{VK_NULL_HANDLE};
    vk::Image image_{};
    VkSampler sampler_{VK_NULL_HANDLE};
    VkFormat format_{VK_FORMAT_UNDEFINED};
};

class CubemapTexture {
  public:
    CubemapTexture() = default;
    CubemapTexture(const vk::Allocator& allocator,
                   const vk::Device& device,
                   const assets::CubemapImageData& cubemap,
                   std::string_view debug_name,
                   TextureColorSpace color_space = TextureColorSpace::linear);
    ~CubemapTexture();

    CubemapTexture(const CubemapTexture&) = delete;
    CubemapTexture& operator=(const CubemapTexture&) = delete;
    CubemapTexture(CubemapTexture&& other) noexcept;
    CubemapTexture& operator=(CubemapTexture&& other) noexcept;

    [[nodiscard]] VkImageView image_view() const noexcept
    {
        return image_.view();
    }
    [[nodiscard]] VkSampler sampler() const noexcept
    {
        return sampler_;
    }
    [[nodiscard]] std::uint32_t mip_levels() const noexcept
    {
        return image_.mip_levels();
    }
    [[nodiscard]] VkImageLayout descriptor_layout() const noexcept
    {
        return VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    }
    [[nodiscard]] VkFormat format() const noexcept
    {
        return format_;
    }

  private:
    void destroy_sampler() noexcept;

    VkDevice device_{VK_NULL_HANDLE};
    vk::Image image_{};
    VkSampler sampler_{VK_NULL_HANDLE};
    VkFormat format_{VK_FORMAT_UNDEFINED};
};

} // namespace lg::render
