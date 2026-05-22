#pragma once

#include "raytracing_cpu/AnalyticGeometry.hpp"
#include "render/Camera.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include <glm/vec3.hpp>

namespace lg::raycpu {

struct Rgb {
    float r{0.0F};
    float g{0.0F};
    float b{0.0F};

    [[nodiscard]] bool operator==(const Rgb&) const = default;
};

struct CpuImage {
    std::uint32_t width{0U};
    std::uint32_t height{0U};
    std::vector<Rgb> pixels{};

    [[nodiscard]] const Rgb& at(std::uint32_t x, std::uint32_t y) const;
};

struct RayTraceMaterial {
    glm::vec3 albedo{0.8F};
};

struct AnalyticScene {
    Camera camera{};
    std::vector<Sphere> spheres{};
    std::vector<Plane> planes{};
    std::vector<RayTraceMaterial> materials{};
    glm::vec3 light_direction{-0.6F, -1.0F, -0.4F};
    glm::vec3 sky_top{0.45F, 0.62F, 0.95F};
    glm::vec3 sky_bottom{0.92F, 0.96F, 1.0F};
};

struct CpuRenderSettings {
    std::uint32_t width{128U};
    std::uint32_t height{72U};
};

[[nodiscard]] AnalyticScene make_default_sphere_scene();
[[nodiscard]] CpuImage render_analytic_scene(const AnalyticScene& scene,
                                             CpuRenderSettings settings);
[[nodiscard]] std::string to_ppm(const CpuImage& image);
void write_ppm(const CpuImage& image, const std::filesystem::path& path);

} // namespace lg::raycpu
