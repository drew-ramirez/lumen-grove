#pragma once

#include <cstdint>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace lg::spacetime {

struct LensingToySettings {
    double mass{1.0};
    double softening_radius{0.25};
    std::uint32_t steps{64U};
    double step_length{0.03};
};

struct LensingToyResult {
    glm::dvec3 direction{0.0, 0.0, 1.0};
    double accumulated_bend{0.0};
    std::uint32_t steps{0U};
};

struct ThinLensSettings {
    double einstein_radius{0.24};
    double softening_radius{0.002};
    double external_shear{0.08};
    glm::dvec2 source_offset{0.08, -0.02};
    double source_orbit_radius{0.12};
    double source_orbit_period{10.0};
};

[[nodiscard]] LensingToySettings
clamp_lensing_toy_settings(LensingToySettings settings) noexcept;
[[nodiscard]] LensingToyResult
bend_lensing_toy_ray(glm::dvec3 origin,
                     glm::dvec3 direction,
                     const LensingToySettings& settings) noexcept;
[[nodiscard]] ThinLensSettings
clamp_thin_lens_settings(ThinLensSettings settings) noexcept;
[[nodiscard]] glm::dvec2
map_thin_lens_image(glm::dvec2 image_position,
                    const ThinLensSettings& settings) noexcept;
[[nodiscard]] glm::dvec2
animated_lensing_source(const ThinLensSettings& settings,
                        double elapsed_seconds) noexcept;

} // namespace lg::spacetime
