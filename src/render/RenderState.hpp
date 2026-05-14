#pragma once

#include <volk.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace lg::render {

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
    VkFrontFace front_face{VK_FRONT_FACE_COUNTER_CLOCKWISE};
    bool depth_test_enabled{false};
    bool depth_write_enabled{false};
    VkCompareOp depth_compare_op{VK_COMPARE_OP_LESS};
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
