#pragma once

#include <cstdint>

#include <glm/mat4x4.hpp>

namespace lg::render {

class Mesh;

struct DrawPacket {
    const Mesh* mesh{nullptr};
    glm::mat4 model{1.0F};
    std::uint32_t sort_key{0};
};

} // namespace lg::render
