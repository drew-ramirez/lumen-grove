#include "spacetime/Integrator.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>

TEST_CASE("ODE integrators handle exponential decay", "[spacetime][integrator]")
{
    const lg::spacetime::OdeState initial{1.0};
    const lg::spacetime::OdeDerivative decay =
        [](double, std::span<const double> state) {
            return lg::spacetime::OdeState{-state[0]};
        };

    auto euler = initial;
    auto rk4 = initial;
    double time = 0.0;
    constexpr double dt = 0.1;
    for (int step = 0; step < 10; ++step) {
        euler = lg::spacetime::euler_step(euler, time, dt, decay);
        rk4 = lg::spacetime::rk4_step(rk4, time, dt, decay);
        time += dt;
    }

    const double exact = std::exp(-1.0);
    REQUIRE(std::abs(rk4[0] - exact) < std::abs(euler[0] - exact));
}

TEST_CASE("Midpoint oscillator stays bounded", "[spacetime][integrator]")
{
    const lg::spacetime::OdeDerivative oscillator =
        [](double, std::span<const double> state) {
            return lg::spacetime::OdeState{state[1], -state[0]};
        };
    const auto next = lg::spacetime::midpoint_step(
        lg::spacetime::OdeState{1.0, 0.0}, 0.0, 0.1, oscillator);

    REQUIRE(next[0] == Catch::Approx(0.995));
    REQUIRE(next[1] == Catch::Approx(-0.1));
}
