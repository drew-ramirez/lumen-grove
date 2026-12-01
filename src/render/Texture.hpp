#pragma once

#include "assets/DdsLoader.hpp"
#include "assets/ImageLoader.hpp"
#include "vk/Image.hpp"

#include <volk.h>

#include <cstdint>
#include <memory>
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

enum class TextureWrapMode {
    repeat,
    clamp_to_edge,
    mirrored_repeat,
};

enum class TextureFilter {
    nearest,
    linear,
};

enum class TextureMipFilter {
    disabled,
    nearest,
    linear,
};

struct TextureSamplerDesc {
    TextureWrapMode wrap_u{TextureWrapMode::repeat};
    TextureWrapMode wrap_v{TextureWrapMode::repeat};
    TextureWrapMode wrap_w{TextureWrapMode::repeat};
    TextureFilter min_filter{TextureFilter::linear};
    TextureFilter mag_filter{TextureFilter::linear};
    TextureMipFilter mip_filter{TextureMipFilter::linear};

    bool operator==(const TextureSamplerDesc&) const = default;
};

[[nodiscard]] VkFormat
texture_format_for_color_space(TextureColorSpace color_space) noexcept;
[[nodiscard]] VkSamplerAddressMode
sampler_address_mode(TextureWrapMode wrap_mode) noexcept;

class Texture {
  public:
    Texture() = default;
    Texture(const vk::Allocator& allocator,
            const vk::Device& device,
            const assets::ImageData& image,
            std::string_view debug_name,
            TextureColorSpace color_space = TextureColorSpace::srgb,
            TextureSamplerDesc sampler = {});
    Texture(const vk::Allocator& allocator,
            const vk::Device& device,
            const assets::DdsImageData& image,
            std::string_view debug_name,
            TextureColorSpace color_space = TextureColorSpace::srgb,
            TextureSamplerDesc sampler = {});
    ~Texture() = default;

    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;
    Texture(Texture&& other) noexcept = default;
    Texture& operator=(Texture&& other) noexcept = default;

    [[nodiscard]] Texture with_sampler(TextureSamplerDesc sampler) const;

    [[nodiscard]] VkImageView image_view() const noexcept
    {
        return image_ ? image_->view() : VK_NULL_HANDLE;
    }
    [[nodiscard]] VkSampler sampler() const noexcept;

    [[nodiscard]] std::uint32_t mip_levels() const noexcept
    {
        return image_ ? image_->mip_levels() : 1U;
    }
    [[nodiscard]] VkImageLayout descriptor_layout() const noexcept
    {
        return VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    }
    [[nodiscard]] VkFormat format() const noexcept
    {
        return image_ ? image_->format() : VK_FORMAT_UNDEFINED;
    }

  private:
    struct Sampler;
    [[nodiscard]] static std::shared_ptr<const Sampler>
    acquire_sampler(VkDevice device,
                    TextureSamplerDesc sampler,
                    std::string_view debug_name);

    std::shared_ptr<vk::Image> image_{};
    std::shared_ptr<const Sampler> sampler_{};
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
