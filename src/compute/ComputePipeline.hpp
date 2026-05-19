#pragma once

#include "vk/Descriptor.hpp"
#include "vk/ShaderInterface.hpp"
#include "vk/ShaderModule.hpp"

#include <volk.h>

#include <filesystem>
#include <span>
#include <string_view>

namespace lg::compute {

struct ComputePipelineCreateInfo {
    VkDevice device{VK_NULL_HANDLE};
    std::filesystem::path shader_path{};
    std::filesystem::path shader_source_path{};
    std::filesystem::path shader_include_root{};
    std::span<const VkDescriptorSetLayoutBinding> descriptor_bindings{};
    std::span<const VkPushConstantRange> push_constant_ranges{};
    const vk::ShaderInterfaceSpec* shader_interface{nullptr};
    std::string_view debug_name{"Compute"};
};

class ComputePipeline {
  public:
    ComputePipeline() = default;
    explicit ComputePipeline(const ComputePipelineCreateInfo& create_info);
    ~ComputePipeline();

    ComputePipeline(const ComputePipeline&) = delete;
    ComputePipeline& operator=(const ComputePipeline&) = delete;
    ComputePipeline(ComputePipeline&& other) noexcept;
    ComputePipeline& operator=(ComputePipeline&& other) noexcept;

    [[nodiscard]] VkPipeline handle() const noexcept
    {
        return pipeline_;
    }
    [[nodiscard]] VkPipelineLayout layout() const noexcept
    {
        return layout_;
    }
    [[nodiscard]] VkDescriptorSetLayout descriptor_set_layout() const noexcept
    {
        return descriptor_layout_.handle();
    }

    void bind(VkCommandBuffer command_buffer) const noexcept;

  private:
    void destroy() noexcept;

    VkDevice device_{VK_NULL_HANDLE};
    vk::ShaderModule shader_{};
    vk::DescriptorSetLayout descriptor_layout_{};
    VkPipelineLayout layout_{VK_NULL_HANDLE};
    VkPipeline pipeline_{VK_NULL_HANDLE};
};

} // namespace lg::compute
