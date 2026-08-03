#include "spacetime/Schwarzschild.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace lg::spacetime {
namespace {

constexpr double radial_epsilon = 1.0e-10;

struct OrbitState {
    double u{0.0};
    double du_dphi{0.0};
};

[[nodiscard]] OrbitState orbit_derivative(const OrbitState& state) noexcept
{
    return {.u = state.du_dphi, .du_dphi = 1.5 * state.u * state.u - state.u};
}

[[nodiscard]] OrbitState add_scaled(const OrbitState& state,
                                    const OrbitState& derivative,
                                    double scale) noexcept
{
    return {.u = state.u + derivative.u * scale,
            .du_dphi = state.du_dphi + derivative.du_dphi * scale};
}

[[nodiscard]] OrbitState rk4_step(const OrbitState& state,
                                  double delta_phi) noexcept
{
    const auto k1 = orbit_derivative(state);
    const auto k2 = orbit_derivative(add_scaled(state, k1, delta_phi * 0.5));
    const auto k3 = orbit_derivative(add_scaled(state, k2, delta_phi * 0.5));
    const auto k4 = orbit_derivative(add_scaled(state, k3, delta_phi));
    return {
        .u =
            state.u + delta_phi / 6.0 * (k1.u + 2.0 * k2.u + 2.0 * k3.u + k4.u),
        .du_dphi = state.du_dphi + delta_phi / 6.0 *
                                       (k1.du_dphi + 2.0 * k2.du_dphi +
                                        2.0 * k3.du_dphi + k4.du_dphi),
    };
}

[[nodiscard]] double orbit_invariant(const OrbitState& state) noexcept
{
    return state.du_dphi * state.du_dphi + state.u * state.u -
           state.u * state.u * state.u;
}

[[nodiscard]] glm::dvec3
orbit_position(double horizon_radius,
               const OrbitState& state,
               double phi,
               const glm::dvec3& radial_basis,
               const glm::dvec3& tangent_basis) noexcept
{
    const auto radial =
        std::cos(phi) * radial_basis + std::sin(phi) * tangent_basis;
    return radial * (horizon_radius / std::max(state.u, radial_epsilon));
}

[[nodiscard]] glm::dvec3
orbit_direction(const OrbitState& state,
                double phi,
                double invariant,
                const glm::dvec3& radial_basis,
                const glm::dvec3& tangent_basis) noexcept
{
    const auto radial =
        std::cos(phi) * radial_basis + std::sin(phi) * tangent_basis;
    const auto azimuthal =
        -std::sin(phi) * radial_basis + std::cos(phi) * tangent_basis;
    const double sine =
        std::clamp(state.u * std::sqrt(std::max(1.0 - state.u, 0.0)) /
                       std::sqrt(std::max(invariant, radial_epsilon)),
                   0.0,
                   1.0);
    const double radial_sign = state.du_dphi > 0.0 ? -1.0 : 1.0;
    const double cosine =
        radial_sign * std::sqrt(std::max(1.0 - sine * sine, 0.0));
    return glm::normalize(radial * cosine + azimuthal * sine);
}

[[nodiscard]] SchwarzschildTraceResult
terminal_result(SchwarzschildTraceStatus status,
                double closest_approach,
                double deflection_radians,
                double impact_parameter,
                double max_invariant_error,
                glm::dvec3 direction,
                std::uint32_t steps,
                std::vector<SchwarzschildTrajectorySegment> trajectory = {})
{
    return {
        .status = status,
        .hit_horizon = status == SchwarzschildTraceStatus::captured,
        .escaped = status == SchwarzschildTraceStatus::escaped,
        .closest_approach = closest_approach,
        .deflection_radians = deflection_radians,
        .impact_parameter = impact_parameter,
        .max_invariant_error = max_invariant_error,
        .escape_direction = direction,
        .steps = steps,
        .trajectory = std::move(trajectory),
    };
}

} // namespace

SchwarzschildSettings
clamp_schwarzschild_settings(SchwarzschildSettings settings) noexcept
{
    settings.mass = std::clamp(settings.mass, 0.001, 64.0);
    settings.horizon_radius = std::clamp(settings.horizon_radius, 0.001, 64.0);
    settings.escape_radius = std::clamp(
        settings.escape_radius, settings.horizon_radius + 1.0, 4096.0);
    settings.step_length = std::clamp(settings.step_length, 0.00001, 0.25);
    settings.max_steps = std::clamp(settings.max_steps, 1U, 1000000U);
    settings.trajectory_stride =
        std::clamp(settings.trajectory_stride, 1U, settings.max_steps);
    return settings;
}

SchwarzschildTraceResult
trace_schwarzschild_ray(glm::dvec3 origin,
                        glm::dvec3 direction,
                        const SchwarzschildSettings& raw_settings)
{
    const auto settings = clamp_schwarzschild_settings(raw_settings);
    const double observer_radius = glm::length(origin);
    const double direction_length = glm::length(direction);
    if (!std::isfinite(observer_radius) || !std::isfinite(direction_length) ||
        direction_length <= radial_epsilon) {
        return terminal_result(SchwarzschildTraceStatus::unresolved,
                               observer_radius,
                               0.0,
                               0.0,
                               0.0,
                               {0.0, 0.0, 1.0},
                               0U);
    }

    const auto ray = direction / direction_length;
    if (observer_radius <= settings.horizon_radius) {
        return terminal_result(SchwarzschildTraceStatus::captured,
                               observer_radius,
                               0.0,
                               0.0,
                               0.0,
                               ray,
                               0U);
    }

    const auto radial_basis = origin / observer_radius;
    const double radial_component = glm::dot(ray, radial_basis);
    const auto tangent_vector = ray - radial_basis * radial_component;
    const double tangent_component = glm::length(tangent_vector);
    if (tangent_component <= radial_epsilon) {
        const auto status = radial_component < 0.0
                                ? SchwarzschildTraceStatus::captured
                                : SchwarzschildTraceStatus::escaped;
        const double closest = status == SchwarzschildTraceStatus::captured
                                   ? settings.horizon_radius
                                   : observer_radius;
        return terminal_result(status, closest, 0.0, 0.0, 0.0, ray, 0U);
    }

    const auto tangent_basis = tangent_vector / tangent_component;
    const double initial_u = settings.horizon_radius / observer_radius;
    const double redshift_factor = std::sqrt(std::max(1.0 - initial_u, 0.0));
    const double impact_parameter = observer_radius * tangent_component /
                                    std::max(redshift_factor, radial_epsilon);
    OrbitState state{
        .u = initial_u,
        .du_dphi =
            -initial_u * redshift_factor * radial_component / tangent_component,
    };
    const double invariant = orbit_invariant(state);
    if (!std::isfinite(invariant) || invariant <= 0.0) {
        return terminal_result(SchwarzschildTraceStatus::unresolved,
                               observer_radius,
                               0.0,
                               impact_parameter,
                               0.0,
                               ray,
                               0U);
    }

    const double escape_u = settings.horizon_radius / settings.escape_radius;
    double phi = 0.0;
    double closest = observer_radius;
    double max_invariant_error = 0.0;
    glm::dvec3 current_direction = ray;
    auto previous_position = origin;
    std::vector<SchwarzschildTrajectorySegment> trajectory{};
    if (settings.record_trajectory) {
        trajectory.reserve(settings.max_steps / settings.trajectory_stride +
                           1U);
    }

    for (std::uint32_t step = 0; step < settings.max_steps; ++step) {
        state = rk4_step(state, settings.step_length);
        phi += settings.step_length;
        if (!std::isfinite(state.u) || !std::isfinite(state.du_dphi)) {
            return terminal_result(SchwarzschildTraceStatus::unresolved,
                                   closest,
                                   0.0,
                                   impact_parameter,
                                   max_invariant_error,
                                   current_direction,
                                   step + 1U,
                                   std::move(trajectory));
        }

        max_invariant_error = std::max(
            max_invariant_error, std::abs(orbit_invariant(state) - invariant));
        if (state.u > radial_epsilon) {
            closest = std::min(closest, settings.horizon_radius / state.u);
        }
        current_direction =
            orbit_direction(state, phi, invariant, radial_basis, tangent_basis);
        const auto current_position = orbit_position(
            settings.horizon_radius, state, phi, radial_basis, tangent_basis);
        if (settings.record_trajectory &&
            ((step + 1U) % settings.trajectory_stride == 0U)) {
            trajectory.push_back(
                {.start = previous_position, .end = current_position});
            previous_position = current_position;
        }

        if (state.u >= 1.0) {
            return terminal_result(SchwarzschildTraceStatus::captured,
                                   settings.horizon_radius,
                                   0.0,
                                   impact_parameter,
                                   max_invariant_error,
                                   current_direction,
                                   step + 1U,
                                   std::move(trajectory));
        }
        if (state.u <= escape_u && state.du_dphi < 0.0) {
            const double cosine =
                std::clamp(glm::dot(ray, current_direction), -1.0, 1.0);
            return terminal_result(SchwarzschildTraceStatus::escaped,
                                   closest,
                                   std::acos(cosine),
                                   impact_parameter,
                                   max_invariant_error,
                                   current_direction,
                                   step + 1U,
                                   std::move(trajectory));
        }
    }

    return terminal_result(SchwarzschildTraceStatus::unresolved,
                           closest,
                           0.0,
                           impact_parameter,
                           max_invariant_error,
                           current_direction,
                           settings.max_steps,
                           std::move(trajectory));
}

glm::dvec3 schwarzschild_sky_color(glm::dvec3 direction) noexcept
{
    const glm::dvec3 ray = glm::normalize(direction);
    const double t = std::clamp(ray.y * 0.5 + 0.5, 0.0, 1.0);
    const double star =
        glm::length(glm::fract(ray * 31.0) - 0.5) < 0.08 ? 1.0 : 0.0;
    return glm::dvec3{0.02, 0.04, 0.09} * (0.5 + t) +
           glm::dvec3{1.0, 0.88, 0.65} * star;
}

} // namespace lg::spacetime
