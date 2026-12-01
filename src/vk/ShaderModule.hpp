#pragma once

#include <volk.h>

#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>

namespace lg::vk {

[[nodiscard]] std::vector<std::uint32_t>
read_spirv_words(const std::filesystem::path& path);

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
    [[nodiscard]] std::span<const std::uint32_t> spirv_words() const noexcept
    {
        return words_;
    }

  private:
    void destroy() noexcept;

    VkDevice device_{VK_NULL_HANDLE};
    VkShaderModule module_{VK_NULL_HANDLE};
    std::vector<std::uint32_t> words_{};
};

} // namespace lg::vk
