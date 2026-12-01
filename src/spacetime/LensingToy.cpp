#include "spacetime/LensingToy.hpp"

#include <algorithm>
#include <cmath>

#include <glm/geometric.hpp>

namespace lg::spacetime {

LensingToySettings
clamp_lensing_toy_settings(LensingToySettings settings) noexcept
{
    settings.mass = std::clamp(settings.mass, 0.0, 64.0);
    settings.softening_radius =
        std::clamp(settings.softening_radius, 0.001, 64.0);
    settings.steps = std::clamp(settings.steps, 1U, 2048U);
    settings.step_length = std::clamp(settings.step_length, 0.0001, 4.0);
    return settings;
}

LensingToyResult
bend_lensing_toy_ray(glm::dvec3 origin,
                     glm::dvec3 direction,
                     const LensingToySettings& raw_settings) noexcept
{
    const auto settings = clamp_lensing_toy_settings(raw_settings);
    glm::dvec3 position = origin;
    glm::dvec3 ray = glm::normalize(direction);
    double accumulated_bend = 0.0;

    for (std::uint32_t step = 0; step < settings.steps; ++step) {
        const double radius = glm::length(position);
        const double safe_radius = std::max(radius, settings.softening_radius);
        const glm::dvec3 to_mass =
            radius > 1.0e-9 ? -position / radius : glm::dvec3{0.0};
        const glm::dvec3 transverse = to_mass - ray * glm::dot(to_mass, ray);
        const double bend =
            settings.mass * settings.step_length / (safe_radius * safe_radius);
        ray = glm::normalize(ray + transverse * bend);
        accumulated_bend += glm::length(transverse * bend);
        position += ray * settings.step_length;
    }

    return LensingToyResult{
        .direction = ray,
        .accumulated_bend = accumulated_bend,
        .steps = settings.steps,
    };
}

ThinLensSettings clamp_thin_lens_settings(ThinLensSettings settings) noexcept
{
    settings.einstein_radius = std::clamp(settings.einstein_radius, 0.0, 4.0);
    settings.softening_radius =
        std::clamp(settings.softening_radius, 1.0e-6, 1.0);
    settings.external_shear = std::clamp(settings.external_shear, -0.45, 0.45);
    settings.source_orbit_radius =
        std::clamp(settings.source_orbit_radius, 0.0, 2.0);
    settings.source_orbit_period =
        std::clamp(settings.source_orbit_period, 0.1, 3600.0);
    return settings;
}

glm::dvec2 map_thin_lens_image(glm::dvec2 image_position,
                               const ThinLensSettings& raw_settings) noexcept
{
    const auto settings = clamp_thin_lens_settings(raw_settings);
    if (settings.einstein_radius == 0.0) {
        return image_position;
    }
    const double radius_squared =
        glm::dot(image_position, image_position) +
        settings.softening_radius * settings.softening_radius;
    const double deflection =
        settings.einstein_radius * settings.einstein_radius / radius_squared;
    return {
        (1.0 - settings.external_shear) * image_position.x -
            deflection * image_position.x,
        (1.0 + settings.external_shear) * image_position.y -
            deflection * image_position.y,
    };
}

glm::dvec2 animated_lensing_source(const ThinLensSettings& raw_settings,
                                   double elapsed_seconds) noexcept
{
    constexpr double two_pi{6.28318530717958647692};
    const auto settings = clamp_thin_lens_settings(raw_settings);
    const double phase =
        two_pi * elapsed_seconds / settings.source_orbit_period;
    return settings.source_offset +
           settings.source_orbit_radius *
               glm::dvec2{std::cos(phase), std::sin(phase)};
}

} // namespace lg::spacetime
