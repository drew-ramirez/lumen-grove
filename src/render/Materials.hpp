#pragma once

#include <glm/vec4.hpp>

namespace lg::render {

enum class MaterialDebugMode : int {
    lit = 0,
    normals = 1,
    tangents = 2,
    bitangents = 3,
};

struct MaterialGpuData {
    glm::vec4 base_color{1.0F, 1.0F, 1.0F, 1.0F};
    glm::vec4 shading{0.45F, 48.0F, 0.0F, 0.0F};
};

static_assert(sizeof(MaterialGpuData) % 16 == 0);

} // namespace lg::render
