#include "compute/SimulationControls.hpp"

#include <algorithm>

namespace lg::compute {

SimulationControls
clamp_simulation_controls(SimulationControls controls) noexcept
{
    controls.seed = std::max(controls.seed, 1U);
    controls.fixed_dt =
        std::clamp(controls.fixed_dt, 1.0F / 240.0F, 1.0F / 15.0F);
    return controls;
}

SimulationStep make_simulation_step(SimulationControls& controls) noexcept
{
    controls = clamp_simulation_controls(controls);
    const bool dispatch = !controls.paused || controls.step_once;
    const SimulationStep step{
        .should_dispatch = dispatch,
        .reset_requested = controls.reset_requested,
        .dt = controls.fixed_dt,
        .seed = controls.seed,
    };
    controls.step_once = false;
    controls.reset_requested = false;
    return step;
}

SimulationDebugCounters
make_simulation_debug_counters(std::uint32_t active_count,
                               std::uint32_t overflow_count,
                               std::uint32_t invalid_value_count,
                               DispatchGroups groups) noexcept
{
    return SimulationDebugCounters{
        .active_count = active_count,
        .overflow_count = overflow_count,
        .invalid_value_count = invalid_value_count,
        .dispatch_group_count = groups.x * groups.y * groups.z,
    };
}

} // namespace lg::compute
