#include "spacetime/NBody.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include <glm/geometric.hpp>

namespace lg::spacetime {
namespace {

[[nodiscard]] std::vector<glm::dvec3> accelerations(const NBodyState& state,
                                                    double softening)
{
    std::vector<glm::dvec3> result(state.bodies.size(), glm::dvec3{0.0});
    for (std::size_t i = 0; i < state.bodies.size(); ++i) {
        for (std::size_t j = i + 1; j < state.bodies.size(); ++j) {
            const glm::dvec3 delta =
                state.bodies[j].position - state.bodies[i].position;
            const double distance_sq =
                glm::dot(delta, delta) + softening * softening;
            const double inverse_distance = 1.0 / std::sqrt(distance_sq);
            const glm::dvec3 direction = delta * inverse_distance;
            const double inverse_square = 1.0 / distance_sq;
            result[i] += direction * state.bodies[j].mass * inverse_square;
            result[j] -= direction * state.bodies[i].mass * inverse_square;
        }
    }
    return result;
}

} // namespace

NBodySettings clamp_nbody_settings(NBodySettings settings) noexcept
{
    settings.time_step = std::clamp(settings.time_step, 0.0, 1.0);
    settings.softening = std::clamp(settings.softening, 0.001, 10.0);
    settings.max_trail_points =
        std::clamp(settings.max_trail_points, 1U, 65536U);
    return settings;
}

NBodyState make_nbody_preset(std::string_view name)
{
    if (name == "figure-eight") {
        return NBodyState{
            .bodies =
                {
                    {.position = {-0.97000436, 0.24308753, 0.0},
                     .velocity = {0.466203685, 0.43236573, 0.0},
                     .mass = 1.0},
                    {.position = {0.97000436, -0.24308753, 0.0},
                     .velocity = {0.466203685, 0.43236573, 0.0},
                     .mass = 1.0},
                    {.position = {0.0, 0.0, 0.0},
                     .velocity = {-0.93240737, -0.86473146, 0.0},
                     .mass = 1.0},
                },
        };
    }
    if (name == "binary") {
        return NBodyState{
            .bodies =
                {
                    {.position = {-1.0, 0.0, 0.0},
                     .velocity = {0.0, 0.34, 0.0},
                     .mass = 3.0},
                    {.position = {1.0, 0.0, 0.0},
                     .velocity = {0.0, -0.34, 0.0},
                     .mass = 3.0},
                },
        };
    }
    if (name == "cluster") {
        return NBodyState{
            .bodies =
                {
                    {.position = {-1.2, 0.0, 0.0},
                     .velocity = {0.0, 0.28, 0.0},
                     .mass = 2.0},
                    {.position = {1.2, 0.0, 0.0},
                     .velocity = {0.0, -0.28, 0.0},
                     .mass = 2.0},
                    {.position = {0.0, 1.4, 0.0},
                     .velocity = {-0.25, 0.0, 0.0},
                     .mass = 1.0},
                },
        };
    }
    throw std::invalid_argument("Unknown N-body preset.");
}

void step_nbody(NBodyState& state, const NBodySettings& raw_settings)
{
    const auto settings = clamp_nbody_settings(raw_settings);
    if (settings.paused || settings.time_step == 0.0) {
        return;
    }

    const auto initial_accelerations = accelerations(state, settings.softening);
    for (std::size_t index = 0; index < state.bodies.size(); ++index) {
        auto& body = state.bodies[index];
        body.velocity +=
            initial_accelerations[index] * (settings.time_step * 0.5);
        body.position += body.velocity * settings.time_step;
    }
    const auto final_accelerations = accelerations(state, settings.softening);
    for (std::size_t index = 0; index < state.bodies.size(); ++index) {
        auto& body = state.bodies[index];
        body.velocity +=
            final_accelerations[index] * (settings.time_step * 0.5);
        state.trail_points.push_back(body.position);
    }
    if (state.trail_points.size() > settings.max_trail_points) {
        state.trail_points.erase(
            state.trail_points.begin(),
            state.trail_points.begin() +
                static_cast<std::ptrdiff_t>(state.trail_points.size() -
                                            settings.max_trail_points));
    }
}

NBodyDiagnostics nbody_diagnostics(const NBodyState& state,
                                   double softening) noexcept
{
    NBodyDiagnostics result{};
    double total_mass = 0.0;
    const double safe_softening = std::max(softening, 0.0);
    for (const auto& body : state.bodies) {
        result.kinetic_energy +=
            0.5 * body.mass * glm::dot(body.velocity, body.velocity);
        result.linear_momentum += body.mass * body.velocity;
        result.center_of_mass += body.mass * body.position;
        total_mass += body.mass;
    }
    for (std::size_t i = 0; i < state.bodies.size(); ++i) {
        for (std::size_t j = i + 1; j < state.bodies.size(); ++j) {
            const glm::dvec3 delta =
                state.bodies[j].position - state.bodies[i].position;
            const double distance = std::sqrt(glm::dot(delta, delta) +
                                              safe_softening * safe_softening);
            result.potential_energy -=
                state.bodies[i].mass * state.bodies[j].mass / distance;
        }
    }
    if (total_mass > 0.0) {
        result.center_of_mass /= total_mass;
    }
    result.total_energy = result.kinetic_energy + result.potential_energy;
    return result;
}

void reset_nbody_trails(NBodyState& state)
{
    state.trail_points.clear();
}

} // namespace lg::spacetime
