#include "spacetime/TovSolver.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>

namespace lg::spacetime {
namespace {

struct TovState {
    double mass{0.0};
    double pressure{0.0};
};

struct TovDerivative {
    double mass{0.0};
    double pressure{0.0};
    bool valid{true};
};

[[nodiscard]] double density_from_pressure(double pressure,
                                           const EquationOfState& eos) noexcept
{
    return pressure > 0.0 ? std::pow(pressure / eos.stiffness, 1.0 / eos.gamma)
                          : 0.0;
}

[[nodiscard]] TovDerivative tov_derivative(double radius,
                                           const TovState& state,
                                           const EquationOfState& eos) noexcept
{
    constexpr double four_pi{12.56637061435917295385};
    const double density = density_from_pressure(state.pressure, eos);
    const double energy_density =
        density + state.pressure / std::max(eos.gamma - 1.0, 0.01);
    const double metric_denominator = radius * (radius - 2.0 * state.mass);
    if (!std::isfinite(energy_density) || metric_denominator <= 1.0e-12) {
        return {.valid = false};
    }
    return {
        .mass = four_pi * radius * radius * energy_density,
        .pressure =
            -(energy_density + state.pressure) *
            (state.mass + four_pi * radius * radius * radius * state.pressure) /
            metric_denominator,
        .valid = true,
    };
}

[[nodiscard]] TovState add_scaled(const TovState& state,
                                  const TovDerivative& derivative,
                                  double scale) noexcept
{
    return {
        .mass = state.mass + derivative.mass * scale,
        .pressure = state.pressure + derivative.pressure * scale,
    };
}

[[nodiscard]] bool rk4_tov_step(double radius,
                                double step,
                                const EquationOfState& eos,
                                TovState& state) noexcept
{
    const auto k1 = tov_derivative(radius, state, eos);
    const auto k2 = tov_derivative(
        radius + step * 0.5, add_scaled(state, k1, step * 0.5), eos);
    const auto k3 = tov_derivative(
        radius + step * 0.5, add_scaled(state, k2, step * 0.5), eos);
    const auto k4 =
        tov_derivative(radius + step, add_scaled(state, k3, step), eos);
    if (!k1.valid || !k2.valid || !k3.valid || !k4.valid) {
        return false;
    }
    state.mass +=
        step / 6.0 * (k1.mass + 2.0 * k2.mass + 2.0 * k3.mass + k4.mass);
    state.pressure +=
        step / 6.0 *
        (k1.pressure + 2.0 * k2.pressure + 2.0 * k3.pressure + k4.pressure);
    return std::isfinite(state.mass) && std::isfinite(state.pressure);
}

} // namespace

TovSettings clamp_tov_settings(TovSettings settings) noexcept
{
    settings.central_density =
        std::clamp(settings.central_density, 0.001, 64.0);
    settings.radius_step = std::clamp(settings.radius_step, 0.001, 4.0);
    settings.surface_pressure =
        std::clamp(settings.surface_pressure, 0.0, settings.central_density);
    settings.max_steps = std::clamp(settings.max_steps, 2U, 8192U);
    settings.eos.stiffness = std::clamp(settings.eos.stiffness, 0.001, 64.0);
    settings.eos.gamma = std::clamp(settings.eos.gamma, 1.01, 4.0);
    return settings;
}

TovProfile solve_tov_profile(const TovSettings& raw_settings)
{
    const auto settings = clamp_tov_settings(raw_settings);
    TovProfile profile{.eos = settings.eos};
    const double central_pressure =
        settings.eos.stiffness *
        std::pow(settings.central_density, settings.eos.gamma);
    const double central_energy =
        settings.central_density +
        central_pressure / std::max(settings.eos.gamma - 1.0, 0.01);
    double radius = settings.radius_step;
    TovState state{
        .mass =
            4.18879020478639098462 * radius * radius * radius * central_energy,
        .pressure = central_pressure,
    };

    for (std::uint32_t step = 0; step < settings.max_steps; ++step) {
        const double density =
            density_from_pressure(state.pressure, settings.eos);
        profile.samples.push_back(TovSample{
            .radius = radius,
            .density = density,
            .pressure = std::max(state.pressure, 0.0),
            .enclosed_mass = state.mass,
        });

        if (state.pressure <= settings.surface_pressure) {
            profile.status = TovSolveStatus::converged;
            profile.surface_radius = radius;
            profile.gravitational_mass = state.mass;
            profile.compactness = state.mass / radius;
            return profile;
        }
        if (radius <= 2.0 * state.mass) {
            profile.status = TovSolveStatus::compactness_limit;
            return profile;
        }
        if (!rk4_tov_step(radius, settings.radius_step, settings.eos, state)) {
            profile.status = radius <= 2.0 * state.mass
                                 ? TovSolveStatus::compactness_limit
                                 : TovSolveStatus::invalid_state;
            return profile;
        }
        radius += settings.radius_step;
    }

    profile.status = TovSolveStatus::max_steps;
    return profile;
}

void write_tov_profile(const TovProfile& profile,
                       const std::filesystem::path& path)
{
    std::ofstream file{path};
    if (!file) {
        throw std::runtime_error("Failed to write TOV profile: " +
                                 path.string());
    }
    file << profile.eos.name << ' ' << profile.eos.stiffness << ' '
         << profile.eos.gamma << ' '
         << static_cast<std::uint32_t>(profile.status) << ' '
         << profile.surface_radius << ' ' << profile.gravitational_mass << ' '
         << profile.compactness << '\n';
    for (const auto& sample : profile.samples) {
        file << sample.radius << ' ' << sample.density << ' ' << sample.pressure
             << ' ' << sample.enclosed_mass << '\n';
    }
}

TovProfile read_tov_profile(const std::filesystem::path& path)
{
    std::ifstream file{path};
    if (!file) {
        throw std::runtime_error("Failed to read TOV profile: " +
                                 path.string());
    }
    TovProfile profile{};
    std::uint32_t status = 0U;
    file >> profile.eos.name >> profile.eos.stiffness >> profile.eos.gamma >>
        status >> profile.surface_radius >> profile.gravitational_mass >>
        profile.compactness;
    profile.status = static_cast<TovSolveStatus>(status);
    TovSample sample{};
    while (file >> sample.radius >> sample.density >> sample.pressure >>
           sample.enclosed_mass) {
        profile.samples.push_back(sample);
    }
    return profile;
}

bool tov_profile_is_monotonic(const TovProfile& profile) noexcept
{
    for (std::size_t index = 1; index < profile.samples.size(); ++index) {
        const auto& previous = profile.samples[index - 1U];
        const auto& current = profile.samples[index];
        if (current.radius <= previous.radius ||
            current.pressure > previous.pressure ||
            current.enclosed_mass < previous.enclosed_mass) {
            return false;
        }
    }
    return !profile.samples.empty();
}

} // namespace lg::spacetime
