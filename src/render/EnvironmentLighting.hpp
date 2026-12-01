#pragma once

#include "vk/Image.hpp"

namespace lg::assets {
struct CubemapImageData;
}

namespace lg::vk {
class Device;
}

namespace lg::render {

class EnvironmentLighting {
  public:
    EnvironmentLighting() = default;
    EnvironmentLighting(const vk::Allocator& allocator,
                        const vk::Device& device,
                        const assets::CubemapImageData& source);
    ~EnvironmentLighting();

    EnvironmentLighting(const EnvironmentLighting&) = delete;
    EnvironmentLighting& operator=(const EnvironmentLighting&) = delete;

    [[nodiscard]] VkSampler sampler() const noexcept
    {
        return sampler_;
    }
    [[nodiscard]] VkImageView irradiance_view() const noexcept
    {
        return irradiance_.view();
    }
    [[nodiscard]] VkImageView prefiltered_view() const noexcept
    {
        return prefiltered_.view();
    }
    [[nodiscard]] VkImageView brdf_lut_view() const noexcept
    {
        return brdf_lut_.view();
    }

  private:
    VkDevice device_{VK_NULL_HANDLE};
    vk::Image irradiance_{};
    vk::Image prefiltered_{};
    vk::Image brdf_lut_{};
    VkSampler sampler_{VK_NULL_HANDLE};
};

} // namespace lg::render
