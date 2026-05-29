#pragma once

#include "render/Handle.hpp"

#include <glm/vec4.hpp>

namespace lg::render {

enum class MaterialDebugMode : int {
    lit = 0,
    normals = 1,
    tangents = 2,
    bitangents = 3,
    base_color = 4,
    metallic = 5,
    roughness = 6,
    occlusion = 7,
    emissive = 8,
    alpha = 9,
    tangent_handedness = 10,
    uv0 = 11,
};

struct MaterialGpuData {
    glm::vec4 base_color{1.0F, 1.0F, 1.0F, 1.0F};
    glm::vec4 pbr_factors{0.0F, 0.55F, 1.0F, 0.0F};
    glm::vec4 emissive{0.0F, 0.0F, 0.0F, 0.0F};
    glm::vec4 ibl_parameters{1.0F, 0.35F, 1.0F, 0.0F};
    glm::vec4 material_controls{0.0F, 0.5F, 1.0F, 0.0F};
};

static_assert(sizeof(MaterialGpuData) % 16 == 0);

enum class MaterialAlphaMode : int {
    opaque = 0,
    mask = 1,
    blend = 2,
};

struct MaterialTextureHandles {
    TextureHandle base_color{};
    TextureHandle metallic_roughness{};
    TextureHandle normal{};
    TextureHandle occlusion{};
    TextureHandle emissive{};
};

struct MaterialDesc {
    MaterialGpuData gpu_data{};
    MaterialTextureHandles textures{};
    MaterialAlphaMode alpha_mode{MaterialAlphaMode::opaque};
    float alpha_cutoff{0.5F};
    bool double_sided{false};
};

} // namespace lg::render
