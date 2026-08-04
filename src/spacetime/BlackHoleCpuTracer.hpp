#pragma once

#include "spacetime/Schwarzschild.hpp"

#include <filesystem>
#include <vector>

#include <glm/vec3.hpp>

namespace lg::spacetime {

struct BlackHoleCpuImage {
    std::uint32_t width{0U};
    std::uint32_t height{0U};
    std::vector<glm::dvec3> pixels{};
};

[[nodiscard]] BlackHoleCpuImage
render_black_hole_cpu_reference(std::uint32_t width,
                                std::uint32_t height,
                                const SchwarzschildSettings& settings);
void write_ppm(const BlackHoleCpuImage& image,
               const std::filesystem::path& path);

} // namespace lg::spacetime
