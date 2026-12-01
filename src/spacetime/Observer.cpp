#include "spacetime/Observer.hpp"

#include <algorithm>
#include <cmath>

namespace lg::spacetime {

ObserverSettings clamp_observer_settings(ObserverSettings settings) noexcept
{
    settings.velocity_fraction_c =
        std::clamp(settings.velocity_fraction_c, -0.95, 0.95);
    return settings;
}

double redshift_factor(double radius, double horizon_radius) noexcept
{
    const double safe_radius = std::max(radius, horizon_radius + 1.0e-6);
    return std::sqrt(std::clamp(1.0 - horizon_radius / safe_radius, 0.0, 1.0));
}

double doppler_factor(double velocity_fraction_c,
                      double direction_dot_velocity) noexcept
{
    const double beta = std::clamp(velocity_fraction_c, -0.95, 0.95);
    const double gamma = 1.0 / std::sqrt(1.0 - beta * beta);
    return 1.0 / (gamma *
                  (1.0 - beta * std::clamp(direction_dot_velocity, -1.0, 1.0)));
}

glm::dvec3
apply_observer_color_shift(glm::dvec3 color,
                           double radius,
                           double horizon_radius,
                           double direction_dot_velocity,
                           const ObserverSettings& raw_settings) noexcept
{
    const auto settings = clamp_observer_settings(raw_settings);
    double factor = 1.0;
    if (settings.redshift_enabled) {
        factor *= redshift_factor(radius, horizon_radius);
    }
    if (settings.doppler_enabled) {
        factor *= doppler_factor(settings.velocity_fraction_c,
                                 direction_dot_velocity);
    }
    factor = std::clamp(factor, 0.1, 4.0);
    return glm::dvec3{color.r * factor,
                      color.g * std::sqrt(factor),
                      color.b / std::sqrt(factor)};
}

} // namespace lg::spacetime
