#pragma once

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
};

static_assert(sizeof(MaterialGpuData) % 16 == 0);

} // namespace lg::render
