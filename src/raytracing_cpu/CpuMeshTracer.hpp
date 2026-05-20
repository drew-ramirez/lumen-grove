#pragma once

#include "raytracing_cpu/Bvh.hpp"
#include "raytracing_cpu/CpuRayTracer.hpp"

#include <vector>

namespace lg::raycpu {

struct TriangleMeshScene {
    Camera camera{};
    std::vector<Triangle> triangles{};
    std::vector<RayTraceMaterial> materials{};
    glm::vec3 light_direction{-0.35F, -1.0F, -0.45F};
    glm::vec3 sky_top{0.36F, 0.5F, 0.82F};
    glm::vec3 sky_bottom{0.88F, 0.92F, 0.98F};
};

[[nodiscard]] TriangleMeshScene make_default_mesh_scene();
[[nodiscard]] CpuImage render_mesh_scene_bvh(const TriangleMeshScene& scene,
                                             CpuRenderSettings settings);

} // namespace lg::raycpu
