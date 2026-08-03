#pragma once

#include <functional>
#include <span>
#include <vector>

namespace lg::spacetime {

using OdeState = std::vector<double>;
using OdeDerivative = std::function<OdeState(double, std::span<const double>)>;

[[nodiscard]] OdeState euler_step(std::span<const double> state,
                                  double time,
                                  double dt,
                                  const OdeDerivative& derivative);
[[nodiscard]] OdeState midpoint_step(std::span<const double> state,
                                     double time,
                                     double dt,
                                     const OdeDerivative& derivative);
[[nodiscard]] OdeState rk4_step(std::span<const double> state,
                                double time,
                                double dt,
                                const OdeDerivative& derivative);

} // namespace lg::spacetime
