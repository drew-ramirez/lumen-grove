#include "raytracing_cpu/CpuRayTracer.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <optional>
#include <sstream>
#include <stdexcept>

#include <glm/geometric.hpp>

namespace lg::raycpu {
namespace {

[[nodiscard]] Rgb to_rgb(glm::vec3 color) noexcept
{
    color = glm::clamp(color, glm::vec3{0.0F}, glm::vec3{1.0F});
    return Rgb{.r = color.r, .g = color.g, .b = color.b};
}

[[nodiscard]] int to_ppm_channel(float value) noexcept
{
    const float clamped = std::clamp(value, 0.0F, 1.0F);
    return static_cast<int>(std::round(clamped * 255.0F));
}

[[nodiscard]] glm::vec3 sky_color(const AnalyticScene& scene,
                                  const Ray& ray) noexcept
{
    const float t = std::clamp(ray.direction.y * 0.5F + 0.5F, 0.0F, 1.0F);
    return glm::mix(scene.sky_bottom, scene.sky_top, t);
}

[[nodiscard]] const RayTraceMaterial&
material_for(const AnalyticScene& scene, std::uint32_t material_id) noexcept
{
    static constexpr RayTraceMaterial fallback_material{
        .albedo = {0.8F, 0.2F, 0.2F},
    };
    if (material_id < scene.materials.size()) {
        return scene.materials[material_id];
    }
    return fallback_material;
}

[[nodiscard]] std::optional<Hit> nearest_hit(const AnalyticScene& scene,
                                             const Ray& ray) noexcept
{
    std::optional<Hit> best_hit{};
    auto best_t = ray.t_max;

    for (const auto& sphere : scene.spheres) {
        auto candidate = intersect_sphere(ray, sphere);
        if (candidate && candidate->t < best_t) {
            best_t = candidate->t;
            best_hit = candidate;
        }
    }

    for (const auto& plane : scene.planes) {
        auto candidate = intersect_plane(ray, plane);
        if (candidate && candidate->t < best_t) {
            best_t = candidate->t;
            best_hit = candidate;
        }
    }

    return best_hit;
}

[[nodiscard]] bool occluded_toward_light(const AnalyticScene& scene,
                                         const Hit& hit,
                                         glm::vec3 light_direction) noexcept
{
    const auto shadow_ray =
        make_ray(hit.position + hit.normal * (default_ray_t_min * 8.0F),
                 -light_direction,
                 default_ray_t_min,
                 1000.0F);
    return nearest_hit(scene, shadow_ray).has_value();
}

[[nodiscard]] Rgb trace_primary(const AnalyticScene& scene,
                                const Ray& ray) noexcept
{
    const auto hit = nearest_hit(scene, ray);
    if (!hit) {
        return to_rgb(sky_color(scene, ray));
    }

    const glm::vec3 light_direction = glm::normalize(scene.light_direction);
    const auto& material = material_for(scene, hit->material_id);
    const float lambert =
        std::max(glm::dot(hit->normal, -light_direction), 0.0F);
    const bool shadowed = occluded_toward_light(scene, *hit, light_direction);
    const float visibility = shadowed ? 0.18F : 1.0F;
    const glm::vec3 ambient{0.08F};
    return to_rgb(material.albedo *
                  (ambient + glm::vec3{lambert * visibility}));
}

} // namespace

const Rgb& CpuImage::at(std::uint32_t x, std::uint32_t y) const
{
    if (x >= width || y >= height) {
        throw std::out_of_range{"CPU ray traced image pixel is out of range."};
    }
    return pixels[static_cast<std::size_t>(y) * width + x];
}

AnalyticScene make_default_sphere_scene()
{
    AnalyticScene scene{};
    scene.camera.position = {0.0F, 0.65F, 4.0F};
    scene.camera.pitch_radians = -0.12F;
    scene.materials = {
        RayTraceMaterial{.albedo = {0.86F, 0.22F, 0.16F}},
        RayTraceMaterial{.albedo = {0.62F, 0.68F, 0.72F}},
    };
    scene.spheres = {Sphere{
        .center = {0.0F, 0.5F, 0.0F},
        .radius = 0.75F,
        .primitive_id = 1U,
        .material_id = 0U,
    }};
    scene.planes = {Plane{
        .point = {0.0F, -0.25F, 0.0F},
        .normal = {0.0F, 1.0F, 0.0F},
        .primitive_id = 2U,
        .material_id = 1U,
    }};
    return scene;
}

CpuImage render_analytic_scene(const AnalyticScene& scene,
                               CpuRenderSettings settings)
{
    settings.width = std::max(settings.width, 1U);
    settings.height = std::max(settings.height, 1U);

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
                trace_primary(scene, ray);
        }
    }

    return image;
}

std::string to_ppm(const CpuImage& image)
{
    std::ostringstream output{};
    output << "P3\n" << image.width << ' ' << image.height << "\n255\n";
    for (std::uint32_t y = 0; y < image.height; ++y) {
        for (std::uint32_t x = 0; x < image.width; ++x) {
            const auto& color = image.at(x, y);
            output << to_ppm_channel(color.r) << ' ' << to_ppm_channel(color.g)
                   << ' ' << to_ppm_channel(color.b) << '\n';
        }
    }
    return output.str();
}

void write_ppm(const CpuImage& image, const std::filesystem::path& path)
{
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path());
    }

    std::ofstream file{path, std::ios::binary};
    if (!file) {
        throw std::runtime_error{"Failed to open CPU ray trace output path: " +
                                 path.string()};
    }

    file << to_ppm(image);
}

} // namespace lg::raycpu
