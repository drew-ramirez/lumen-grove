#pragma once

#include <volk.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace lg::vk {

struct ScannedDescriptorBinding {
    std::uint32_t set{0};
    std::uint32_t binding{0};
    VkDescriptorType descriptor_type{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER};
    VkShaderStageFlags stages{0};
    std::string name{};
};

struct ScannedPushConstant {
    VkShaderStageFlags stages{0};
    std::string name{};
};

struct ScannedVertexInput {
    std::uint32_t location{0};
    std::string name{};
};

struct ShaderSourceScan {
    std::filesystem::path source_path{};
    VkShaderStageFlags stage{0};
    std::vector<ScannedDescriptorBinding> descriptors{};
    std::vector<ScannedPushConstant> push_constants{};
    std::vector<ScannedVertexInput> vertex_inputs{};
};

[[nodiscard]] std::string
load_shader_source_with_includes(const std::filesystem::path& path,
                                 const std::filesystem::path& include_root);

[[nodiscard]] ShaderSourceScan
scan_shader_source(const std::filesystem::path& path,
                   VkShaderStageFlags stage,
                   const std::filesystem::path& include_root);

[[nodiscard]] ShaderSourceScan
scan_shader_source_text(std::string_view source, VkShaderStageFlags stage);

} // namespace lg::vk