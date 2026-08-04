#include "spacetime/Kerr.hpp"

#include <algorithm>

namespace lg::spacetime {

KerrSettings clamp_kerr_settings(KerrSettings settings) noexcept
{
    settings.mass = std::clamp(settings.mass, 0.001, 64.0);
    settings.spin = std::clamp(settings.spin, -0.99, 0.99);
    return settings;
}

double schwarzschild_equivalent_offset(double impact_parameter,
                                       double mass) noexcept
{
    const double safe_impact = std::max(std::abs(impact_parameter), 0.001);
    return (2.0 * std::max(mass, 0.001)) / safe_impact;
}

double kerr_frame_drag_offset(double impact_parameter,
                              const KerrSettings& raw_settings) noexcept
{
    const auto settings = clamp_kerr_settings(raw_settings);
    const double base =
        schwarzschild_equivalent_offset(impact_parameter, settings.mass);
    return base + settings.spin * settings.mass /
                      std::max(impact_parameter * impact_parameter, 0.001);
}

} // namespace lg::spacetime
