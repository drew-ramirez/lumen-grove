#pragma once

#include <volk.h>

#include <filesystem>

namespace lg::vk {

class ShaderModule {
  public:
    ShaderModule() = default;
    ShaderModule(VkDevice device, const std::filesystem::path& path);
    ~ShaderModule();

    ShaderModule(const ShaderModule&) = delete;
    ShaderModule& operator=(const ShaderModule&) = delete;
    ShaderModule(ShaderModule&& other) noexcept;
    ShaderModule& operator=(ShaderModule&& other) noexcept;

    [[nodiscard]] VkShaderModule handle() const noexcept
    {
        return module_;
    }

  private:
    void destroy() noexcept;

    VkDevice device_{VK_NULL_HANDLE};
    VkShaderModule module_{VK_NULL_HANDLE};
};

} // namespace lg::vk
