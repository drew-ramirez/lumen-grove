#pragma once

#include <glm/vec4.hpp>

namespace lg::render {

struct MaterialGpuData {
    glm::vec4 base_color{1.0F, 1.0F, 1.0F, 1.0F};
};

static_assert(sizeof(MaterialGpuData) % 16 == 0);

} // namespace lg::render
