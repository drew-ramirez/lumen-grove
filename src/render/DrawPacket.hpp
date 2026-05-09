#pragma once

#include <glm/mat4x4.hpp>

namespace lg::render {

class Mesh;

struct DrawPacket {
    const Mesh* mesh{nullptr};
    glm::mat4 model{1.0F};
};

} // namespace lg::render
