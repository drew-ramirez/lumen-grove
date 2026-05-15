#pragma once

#include "render/Bounds.hpp"
#include "render/DrawPacket.hpp"

#include <array>
#include <span>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace lg::render {

struct FrustumPlane {
    glm::vec3 normal{0.0F, 0.0F, 1.0F};
    float distance{0.0F};
};

struct Frustum {
    std::array<FrustumPlane, 6> planes{};
};

[[nodiscard]] Frustum frustum_from_view_projection(const glm::mat4& matrix);
[[nodiscard]] bool intersects(const Frustum& frustum, SphereBounds bounds);
[[nodiscard]] std::vector<DrawPacket>
cull_draw_packets(std::span<const DrawPacket> draws, const Frustum& frustum);

} // namespace lg::render
