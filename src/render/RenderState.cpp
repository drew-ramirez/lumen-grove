#include "render/RenderState.hpp"

#include <algorithm>
#include <functional>
#include <utility>

namespace lg::render {
namespace {

template <typename T> void hash_combine(std::size_t& seed, const T& value)
{
    seed ^= std::hash<T>{}(value) + 0x9E3779B97F4A7C15ULL + (seed << 6U) +
            (seed >> 2U);
}

[[nodiscard]] bool push_constant_equal(const VkPushConstantRange& left,
                                       const VkPushConstantRange& right)
{
    return left.stageFlags == right.stageFlags && left.offset == right.offset &&
           left.size == right.size;
}

} // namespace

std::string_view material_variant_name(MaterialVariant variant) noexcept
{
    switch (variant) {
    case MaterialVariant::opaque:
        return "Opaque";
    case MaterialVariant::alpha_mask:
        return "AlphaMask";
    case MaterialVariant::transparent:
        return "Transparent";
    case MaterialVariant::double_sided:
        return "DoubleSided";
    case MaterialVariant::depth_only:
        return "DepthOnly";
    case MaterialVariant::skinned_placeholder:
        return "SkinnedPlaceholder";
    }
    return "Unknown";
}

bool operator==(const RenderStateDesc& left,
                const RenderStateDesc& right) noexcept
{
    return left.variant == right.variant && left.topology == right.topology &&
           left.cull_mode == right.cull_mode &&
           left.front_face == right.front_face &&
           left.depth_test_enabled == right.depth_test_enabled &&
           left.depth_write_enabled == right.depth_write_enabled &&
           left.depth_compare_op == right.depth_compare_op &&
           left.color_blend_enabled == right.color_blend_enabled &&
           left.color_format == right.color_format &&
           left.depth_format == right.depth_format &&
           left.vertex_shader == right.vertex_shader &&
           left.fragment_shader == right.fragment_shader &&
           left.descriptor_layouts == right.descriptor_layouts &&
           left.dynamic_states == right.dynamic_states &&
           left.push_constant_ranges.size() ==
               right.push_constant_ranges.size() &&
           std::equal(left.push_constant_ranges.begin(),
                      left.push_constant_ranges.end(),
                      right.push_constant_ranges.begin(),
                      push_constant_equal);
}

RenderStateDesc make_render_state_desc(MaterialVariant variant,
                                       VkFormat color_format,
                                       VkFormat depth_format,
                                       std::string vertex_shader,
                                       std::string fragment_shader)
{
    RenderStateDesc desc{
        .variant = variant,
        .color_format = color_format,
        .depth_format = depth_format,
        .vertex_shader = std::move(vertex_shader),
        .fragment_shader = std::move(fragment_shader),
    };

    switch (variant) {
    case MaterialVariant::opaque:
        desc.depth_test_enabled = depth_format != VK_FORMAT_UNDEFINED;
        desc.depth_write_enabled = desc.depth_test_enabled;
        desc.color_blend_enabled = false;
        break;
    case MaterialVariant::alpha_mask:
        desc.depth_test_enabled = depth_format != VK_FORMAT_UNDEFINED;
        desc.depth_write_enabled = desc.depth_test_enabled;
        desc.color_blend_enabled = false;
        break;
    case MaterialVariant::transparent:
        desc.depth_test_enabled = depth_format != VK_FORMAT_UNDEFINED;
        desc.depth_write_enabled = false;
        desc.color_blend_enabled = true;
        break;
    case MaterialVariant::double_sided:
        desc.depth_test_enabled = depth_format != VK_FORMAT_UNDEFINED;
        desc.depth_write_enabled = desc.depth_test_enabled;
        desc.cull_mode = VK_CULL_MODE_NONE;
        break;
    case MaterialVariant::depth_only:
        desc.color_format = VK_FORMAT_UNDEFINED;
        desc.depth_test_enabled = depth_format != VK_FORMAT_UNDEFINED;
        desc.depth_write_enabled = desc.depth_test_enabled;
        break;
    case MaterialVariant::skinned_placeholder:
        desc.depth_test_enabled = depth_format != VK_FORMAT_UNDEFINED;
        desc.depth_write_enabled = desc.depth_test_enabled;
        break;
    }

    return desc;
}

std::size_t hash_render_state(const RenderStateDesc& desc)
{
    std::size_t seed = 0;
    hash_combine(seed, static_cast<std::uint32_t>(desc.variant));
    hash_combine(seed, static_cast<std::uint32_t>(desc.topology));
    hash_combine(seed, static_cast<std::uint32_t>(desc.cull_mode));
    hash_combine(seed, static_cast<std::uint32_t>(desc.front_face));
    hash_combine(seed, desc.depth_test_enabled);
    hash_combine(seed, desc.depth_write_enabled);
    hash_combine(seed, static_cast<std::uint32_t>(desc.depth_compare_op));
    hash_combine(seed, desc.color_blend_enabled);
    hash_combine(seed, static_cast<std::uint32_t>(desc.color_format));
    hash_combine(seed, static_cast<std::uint32_t>(desc.depth_format));
    hash_combine(seed, desc.vertex_shader);
    hash_combine(seed, desc.fragment_shader);
    for (const auto layout : desc.descriptor_layouts) {
        hash_combine(seed, layout);
    }
    for (const auto& range : desc.push_constant_ranges) {
        hash_combine(seed, range.stageFlags);
        hash_combine(seed, range.offset);
        hash_combine(seed, range.size);
    }
    for (const auto state : desc.dynamic_states) {
        hash_combine(seed, static_cast<std::uint32_t>(state));
    }
    return seed;
}

std::size_t
RenderStateDescHash::operator()(const RenderStateDesc& desc) const noexcept
{
    return hash_render_state(desc);
}

} // namespace lg::render
