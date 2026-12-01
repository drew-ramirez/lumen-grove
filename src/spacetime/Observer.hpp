#pragma once

#include <glm/vec3.hpp>

namespace lg::spacetime {

struct ObserverSettings {
    double velocity_fraction_c{0.0};
    bool redshift_enabled{true};
    bool doppler_enabled{true};
};

[[nodiscard]] ObserverSettings
clamp_observer_settings(ObserverSettings settings) noexcept;
[[nodiscard]] double redshift_factor(double radius,
                                     double horizon_radius) noexcept;
[[nodiscard]] double doppler_factor(double velocity_fraction_c,
                                    double direction_dot_velocity) noexcept;
[[nodiscard]] glm::dvec3
apply_observer_color_shift(glm::dvec3 color,
                           double radius,
                           double horizon_radius,
                           double direction_dot_velocity,
                           const ObserverSettings& settings) noexcept;

} // namespace lg::spacetime
