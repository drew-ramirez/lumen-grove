#include "vk/ShaderModule.hpp"

#include "vk/DebugUtils.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <stdexcept>
#include <utility>
#include <vector>

namespace lg::vk {

std::vector<std::uint32_t> read_spirv_words(const std::filesystem::path& path)
{
    std::ifstream file{path, std::ios::binary | std::ios::ate};
    if (!file) {
        throw std::runtime_error("Failed to open shader module: " +
                                 path.string());
    }

    const auto size = file.tellg();
    if (size <= 0 ||
        size % static_cast<std::streamoff>(sizeof(std::uint32_t)) != 0) {
        throw std::runtime_error("Invalid SPIR-V byte size: " + path.string());
    }

    std::vector<std::uint32_t> words(static_cast<std::size_t>(size) /
                                     sizeof(std::uint32_t));
    file.seekg(0, std::ios::beg);
    file.read(reinterpret_cast<char*>(words.data()),
              static_cast<std::streamsize>(size));
    if (!file) {
        throw std::runtime_error("Failed to read shader module: " +
                                 path.string());
    }
    return words;
}

ShaderModule::ShaderModule(VkDevice device, const std::filesystem::path& path)
    : device_{device}, words_{read_spirv_words(path)}
{
    const VkShaderModuleCreateInfo create_info{
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .codeSize = words_.size() * sizeof(std::uint32_t),
        .pCode = words_.data(),
    };

    if (vkCreateShaderModule(device_, &create_info, nullptr, &module_) !=
        VK_SUCCESS) {
        throw std::runtime_error("Failed to create shader module: " +
                                 path.string());
    }

    set_object_name(device_,
                    VK_OBJECT_TYPE_SHADER_MODULE,
                    object_handle(module_),
                    path.filename().string());
}

ShaderModule::~ShaderModule()
{
    destroy();
}

ShaderModule::ShaderModule(ShaderModule&& other) noexcept
    : device_{std::exchange(other.device_, VK_NULL_HANDLE)},
      module_{std::exchange(other.module_, VK_NULL_HANDLE)},
      words_{std::move(other.words_)}
{
}

ShaderModule& ShaderModule::operator=(ShaderModule&& other) noexcept
{
    if (this != &other) {
        destroy();
        device_ = std::exchange(other.device_, VK_NULL_HANDLE);
        module_ = std::exchange(other.module_, VK_NULL_HANDLE);
        words_ = std::move(other.words_);
    }
    return *this;
}

void ShaderModule::destroy() noexcept
{
    if (module_ != VK_NULL_HANDLE) {
        vkDestroyShaderModule(device_, module_, nullptr);
        module_ = VK_NULL_HANDLE;
    }
}

} // namespace lg::vk
