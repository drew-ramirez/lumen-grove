#pragma once

namespace lg::spacetime {

struct KerrSettings {
    double mass{1.0};
    double spin{0.0};
};

[[nodiscard]] KerrSettings clamp_kerr_settings(KerrSettings settings) noexcept;
[[nodiscard]] double
kerr_frame_drag_offset(double impact_parameter,
                       const KerrSettings& settings) noexcept;
[[nodiscard]] double schwarzschild_equivalent_offset(double impact_parameter,
                                                     double mass) noexcept;

} // namespace lg::spacetime
