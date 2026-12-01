#pragma once

#include <volk.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace lg::render {

inline constexpr float reversed_depth_clear_value = 0.0F;

[[nodiscard]] inline VkViewport world_viewport(VkExtent2D extent) noexcept
{
    const auto height = static_cast<float>(extent.height);
    return VkViewport{
        .x = 0.0F,
        .y = height,
        .width = static_cast<float>(extent.width),
        .height = -height,
        .minDepth = 0.0F,
        .maxDepth = 1.0F,
    };
}

enum class MaterialVariant : std::uint8_t {
    opaque,
    alpha_mask,
    transparent,
    double_sided,
    depth_only,
    skinned_placeholder,
};

[[nodiscard]] std::string_view
material_variant_name(MaterialVariant variant) noexcept;

struct RenderStateDesc {
    MaterialVariant variant{MaterialVariant::opaque};
    VkPrimitiveTopology topology{VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
    VkCullModeFlags cull_mode{VK_CULL_MODE_NONE};
    // A negative-height world viewport preserves authored CCW front faces.
    VkFrontFace front_face{VK_FRONT_FACE_COUNTER_CLOCKWISE};
    bool depth_test_enabled{false};
    bool depth_write_enabled{false};
    VkCompareOp depth_compare_op{VK_COMPARE_OP_GREATER_OR_EQUAL};
    bool color_blend_enabled{false};
    VkFormat color_format{VK_FORMAT_UNDEFINED};
    VkFormat depth_format{VK_FORMAT_UNDEFINED};
    std::string vertex_shader{};
    std::string fragment_shader{};
    std::vector<std::uint64_t> descriptor_layouts{};
    std::vector<VkPushConstantRange> push_constant_ranges{};
    std::vector<VkDynamicState> dynamic_states{
        VK_DYNAMIC_STATE_VIEWPORT,
        VK_DYNAMIC_STATE_SCISSOR,
    };
};

[[nodiscard]] bool operator==(const RenderStateDesc& left,
                              const RenderStateDesc& right) noexcept;

[[nodiscard]] RenderStateDesc
make_render_state_desc(MaterialVariant variant,
                       VkFormat color_format,
                       VkFormat depth_format,
                       std::string vertex_shader,
                       std::string fragment_shader);

[[nodiscard]] std::size_t hash_render_state(const RenderStateDesc& desc);

struct RenderStateDescHash {
    [[nodiscard]] std::size_t
    operator()(const RenderStateDesc& desc) const noexcept;
};

} // namespace lg::render
