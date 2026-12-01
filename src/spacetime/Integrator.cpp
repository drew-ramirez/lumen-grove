#include "spacetime/Integrator.hpp"

#include <stdexcept>

namespace lg::spacetime {
namespace {

[[nodiscard]] OdeState
add_scaled(std::span<const double> a, std::span<const double> b, double scale)
{
    if (a.size() != b.size()) {
        throw std::invalid_argument("ODE state derivative size mismatch.");
    }
    OdeState result(a.size(), 0.0);
    for (std::size_t index = 0; index < a.size(); ++index) {
        result[index] = a[index] + b[index] * scale;
    }
    return result;
}

[[nodiscard]] OdeState checked_derivative(const OdeDerivative& derivative,
                                          double time,
                                          std::span<const double> state)
{
    const auto result = derivative(time, state);
    if (result.size() != state.size()) {
        throw std::invalid_argument("ODE derivative returned wrong size.");
    }
    return result;
}

} // namespace

OdeState euler_step(std::span<const double> state,
                    double time,
                    double dt,
                    const OdeDerivative& derivative)
{
    return add_scaled(state, checked_derivative(derivative, time, state), dt);
}

OdeState midpoint_step(std::span<const double> state,
                       double time,
                       double dt,
                       const OdeDerivative& derivative)
{
    const auto k1 = checked_derivative(derivative, time, state);
    const auto midpoint = add_scaled(state, k1, dt * 0.5);
    const auto k2 = checked_derivative(derivative, time + dt * 0.5, midpoint);
    return add_scaled(state, k2, dt);
}

OdeState rk4_step(std::span<const double> state,
                  double time,
                  double dt,
                  const OdeDerivative& derivative)
{
    const auto k1 = checked_derivative(derivative, time, state);
    const auto s2 = add_scaled(state, k1, dt * 0.5);
    const auto k2 = checked_derivative(derivative, time + dt * 0.5, s2);
    const auto s3 = add_scaled(state, k2, dt * 0.5);
    const auto k3 = checked_derivative(derivative, time + dt * 0.5, s3);
    const auto s4 = add_scaled(state, k3, dt);
    const auto k4 = checked_derivative(derivative, time + dt, s4);

    OdeState result(state.size(), 0.0);
    for (std::size_t index = 0; index < state.size(); ++index) {
        result[index] =
            state[index] + (dt / 6.0) * (k1[index] + 2.0 * k2[index] +
                                         2.0 * k3[index] + k4[index]);
    }
    return result;
}

} // namespace lg::spacetime
