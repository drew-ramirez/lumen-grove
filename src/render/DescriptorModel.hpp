#pragma once

#include <cstdint>

namespace lg::render {

namespace descriptor_sets {
inline constexpr std::uint32_t global = 0;
inline constexpr std::uint32_t material = 1;
inline constexpr std::uint32_t object = 2;
inline constexpr std::uint32_t count = 3;
} // namespace descriptor_sets

namespace descriptor_bindings {
inline constexpr std::uint32_t camera = 0;
inline constexpr std::uint32_t lighting = 1;
inline constexpr std::uint32_t shadow_data = 2;
inline constexpr std::uint32_t shadow_map = 3;
inline constexpr std::uint32_t material_data = 0;
inline constexpr std::uint32_t base_color_texture = 1;
inline constexpr std::uint32_t normal_texture = 2;
inline constexpr std::uint32_t irradiance_map = 3;
inline constexpr std::uint32_t prefiltered_environment = 4;
inline constexpr std::uint32_t brdf_lut = 5;
inline constexpr std::uint32_t metallic_roughness_texture = 6;
inline constexpr std::uint32_t occlusion_texture = 7;
inline constexpr std::uint32_t emissive_texture = 8;
} // namespace descriptor_bindings

namespace post_descriptor_bindings {
inline constexpr std::uint32_t scene_color = 0;
inline constexpr std::uint32_t bloom_color = 1;
inline constexpr std::uint32_t source_color = 0;
} // namespace post_descriptor_bindings

namespace shader_manifest {
inline constexpr const char* bindings_include = "common/bindings.glsl";
inline constexpr const char* global_set_macro = "LG_SET_GLOBAL";
inline constexpr const char* material_set_macro = "LG_SET_MATERIAL";
inline constexpr const char* object_set_macro = "LG_SET_OBJECT";
} // namespace shader_manifest

} // namespace lg::render
