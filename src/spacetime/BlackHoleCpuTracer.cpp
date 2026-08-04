#include "spacetime/BlackHoleCpuTracer.hpp"

#include <algorithm>
#include <fstream>
#include <stdexcept>

#include <glm/geometric.hpp>

namespace lg::spacetime {

BlackHoleCpuImage
render_black_hole_cpu_reference(std::uint32_t width,
                                std::uint32_t height,
                                const SchwarzschildSettings& settings)
{
    width = std::max(width, 1U);
    height = std::max(height, 1U);
    BlackHoleCpuImage image{
        .width = width,
        .height = height,
        .pixels =
            std::vector<glm::dvec3>(static_cast<std::size_t>(width) * height),
    };

    const glm::dvec3 origin{0.0, 0.0, -8.0};
    for (std::uint32_t y = 0; y < height; ++y) {
        for (std::uint32_t x = 0; x < width; ++x) {
            const double u =
                (static_cast<double>(x) + 0.5) / static_cast<double>(width);
            const double v =
                (static_cast<double>(y) + 0.5) / static_cast<double>(height);
            const glm::dvec3 direction = glm::normalize(
                glm::dvec3{(u * 2.0 - 1.0) * 1.4, (v * 2.0 - 1.0) * 0.8, 1.7});
            const auto trace =
                trace_schwarzschild_ray(origin, direction, settings);
            const auto index = static_cast<std::size_t>(y) * width + x;
            image.pixels[index] =
                trace.hit_horizon
                    ? glm::dvec3{0.0}
                    : schwarzschild_sky_color(trace.escape_direction);
        }
    }
    return image;
}

void write_ppm(const BlackHoleCpuImage& image,
               const std::filesystem::path& path)
{
    std::ofstream file{path};
    if (!file) {
        throw std::runtime_error("Failed to write PPM: " + path.string());
    }
    file << "P3\n" << image.width << ' ' << image.height << "\n255\n";
    for (const auto color : image.pixels) {
        const auto clamped =
            glm::clamp(color, glm::dvec3{0.0}, glm::dvec3{1.0});
        file << static_cast<int>(clamped.r * 255.0) << ' '
             << static_cast<int>(clamped.g * 255.0) << ' '
             << static_cast<int>(clamped.b * 255.0) << '\n';
    }
}

} // namespace lg::spacetime
