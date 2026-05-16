#include "compute/SimulationControls.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Simulation controls clamp seed and fixed timestep",
          "[compute][simulation-controls]")
{
    const auto controls =
        lg::compute::clamp_simulation_controls(lg::compute::SimulationControls{
            .seed = 0U,
            .fixed_dt = 1.0F,
        });

    REQUIRE(controls.seed == 1U);
    REQUIRE(controls.fixed_dt == 1.0F / 15.0F);
}

TEST_CASE("Simulation step consumes one-shot controls",
          "[compute][simulation-controls]")
{
    lg::compute::SimulationControls controls{
        .paused = true,
        .step_once = true,
        .reset_requested = true,
        .seed = 42U,
        .fixed_dt = 1.0F / 120.0F,
    };

    const auto step = lg::compute::make_simulation_step(controls);

    REQUIRE(step.should_dispatch);
    REQUIRE(step.reset_requested);
    REQUIRE(step.seed == 42U);
    REQUIRE(step.dt == 1.0F / 120.0F);
    REQUIRE_FALSE(controls.step_once);
    REQUIRE_FALSE(controls.reset_requested);
}

TEST_CASE("Simulation debug counters summarize dispatch groups",
          "[compute][simulation-controls]")
{
    const auto counters = lg::compute::make_simulation_debug_counters(
        128U, 2U, 1U, lg::compute::DispatchGroups{.x = 4U, .y = 3U, .z = 2U});

    REQUIRE(counters.active_count == 128U);
    REQUIRE(counters.overflow_count == 2U);
    REQUIRE(counters.invalid_value_count == 1U);
    REQUIRE(counters.dispatch_group_count == 24U);
}
