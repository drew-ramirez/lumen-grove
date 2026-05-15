#pragma once

#include "render/Handle.hpp"

#include <cstdint>

#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

namespace lg::render {

class Mesh;

struct DrawPacket {
    MeshHandle mesh_handle{};
    MaterialHandle material_handle{};
    PipelineHandle pipeline_handle{};
    const Mesh* mesh{nullptr};
    glm::mat4 model{1.0F};
    glm::vec4 local_bounds_sphere{0.0F, 0.0F, 0.0F, 1.0F};
    std::uint32_t sort_key{0};
};

} // namespace lg::render
