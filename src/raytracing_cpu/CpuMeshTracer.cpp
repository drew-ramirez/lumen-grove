#include "raytracing_cpu/CpuMeshTracer.hpp"

#include <algorithm>
#include <optional>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace lg::raycpu {
namespace {

[[nodiscard]] Rgb to_rgb(glm::vec3 color) noexcept
{
    color = glm::clamp(color, glm::vec3{0.0F}, glm::vec3{1.0F});
    return Rgb{.r = color.r, .g = color.g, .b = color.b};
}

[[nodiscard]] glm::vec3 sky_color(const TriangleMeshScene& scene,
                                  const Ray& ray) noexcept
{
    const float t = std::clamp(ray.direction.y * 0.5F + 0.5F, 0.0F, 1.0F);
    return glm::mix(scene.sky_bottom, scene.sky_top, t);
}

[[nodiscard]] const RayTraceMaterial&
material_for(const TriangleMeshScene& scene, std::uint32_t material_id) noexcept
{
    static constexpr RayTraceMaterial fallback_material{
        .albedo = {0.7F, 0.7F, 0.7F},
    };
    if (material_id < scene.materials.size()) {
        return scene.materials[material_id];
    }
    return fallback_material;
}

[[nodiscard]] bool occluded_toward_light(const TriangleMeshScene& scene,
                                         const Bvh& bvh,
                                         const Hit& hit,
                                         glm::vec3 light_direction) noexcept
{
    const auto shadow_ray =
        make_ray(hit.position + hit.normal * (default_ray_t_min * 8.0F),
                 -light_direction,
                 default_ray_t_min,
                 1000.0F);
    return intersect_bvh(bvh, scene.triangles, shadow_ray).has_value();
}

[[nodiscard]] Rgb trace_mesh(const TriangleMeshScene& scene,
                             const Bvh& bvh,
                             const Ray& ray) noexcept
{
    const auto hit = intersect_bvh(bvh, scene.triangles, ray);
    if (!hit) {
        return to_rgb(sky_color(scene, ray));
    }

    const glm::vec3 light_direction = glm::normalize(scene.light_direction);
    const float lambert =
        std::max(glm::dot(hit->normal, -light_direction), 0.0F);
    const bool shadowed =
        occluded_toward_light(scene, bvh, *hit, light_direction);
    const float visibility = shadowed ? 0.2F : 1.0F;
    const auto& material = material_for(scene, hit->material_id);
    return to_rgb(material.albedo *
                  (glm::vec3{0.08F} + glm::vec3{lambert * visibility}));
}

} // namespace

TriangleMeshScene make_default_mesh_scene()
{
    TriangleMeshScene scene{};
    scene.camera.position = {0.0F, 0.1F, 3.2F};
    scene.camera.pitch_radians = -0.05F;
    scene.materials = {
        RayTraceMaterial{.albedo = {0.16F, 0.64F, 0.42F}},
        RayTraceMaterial{.albedo = {0.86F, 0.72F, 0.28F}},
    };

    scene.triangles = {
        Triangle{
            .p0 = {-1.1F, -0.8F, 0.0F},
            .p1 = {1.1F, -0.8F, 0.0F},
            .p2 = {0.0F, 0.9F, 0.0F},
            .primitive_id = 10U,
            .material_id = 0U,
        },
        Triangle{
            .p0 = {-0.65F, -0.55F, -0.85F},
            .p1 = {0.65F, -0.55F, -0.85F},
            .p2 = {0.0F, 0.45F, -0.85F},
            .primitive_id = 11U,
            .material_id = 1U,
        },
    };
    return scene;
}

CpuImage render_mesh_scene_bvh(const TriangleMeshScene& scene,
                               CpuRenderSettings settings)
{
    settings.width = std::max(settings.width, 1U);
    settings.height = std::max(settings.height, 1U);

    const Bvh bvh = build_median_bvh(scene.triangles, 2U);
    CpuImage image{
        .width = settings.width,
        .height = settings.height,
        .pixels = {},
    };
    image.pixels.resize(static_cast<std::size_t>(settings.width) *
                        settings.height);

    for (std::uint32_t y = 0; y < settings.height; ++y) {
        for (std::uint32_t x = 0; x < settings.width; ++x) {
            const auto ray =
                make_camera_ray(scene.camera,
                                CameraRasterSample{.pixel_x = x,
                                                   .pixel_y = y,
                                                   .width = settings.width,
                                                   .height = settings.height});
            image.pixels[static_cast<std::size_t>(y) * settings.width + x] =
                trace_mesh(scene, bvh, ray);
        }
    }

    return image;
}

} // namespace lg::raycpu
