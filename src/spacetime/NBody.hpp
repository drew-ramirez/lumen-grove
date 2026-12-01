#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

#include <glm/vec3.hpp>

namespace lg::spacetime {

struct NBodyBody {
    glm::dvec3 position{0.0};
    glm::dvec3 velocity{0.0};
    double mass{1.0};
};

struct NBodySettings {
    double time_step{0.01};
    double softening{0.05};
    std::uint32_t max_trail_points{256U};
    bool paused{false};
};

struct NBodyState {
    std::vector<NBodyBody> bodies{};
    std::vector<glm::dvec3> trail_points{};
};

struct NBodyDiagnostics {
    double kinetic_energy{0.0};
    double potential_energy{0.0};
    double total_energy{0.0};
    glm::dvec3 linear_momentum{0.0};
    glm::dvec3 center_of_mass{0.0};
};

[[nodiscard]] NBodySettings
clamp_nbody_settings(NBodySettings settings) noexcept;
[[nodiscard]] NBodyState make_nbody_preset(std::string_view name);
void step_nbody(NBodyState& state, const NBodySettings& settings);
void reset_nbody_trails(NBodyState& state);
[[nodiscard]] NBodyDiagnostics nbody_diagnostics(const NBodyState& state,
                                                 double softening) noexcept;

} // namespace lg::spacetime
