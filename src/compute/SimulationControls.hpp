#pragma once

#include "compute/Dispatch.hpp"

#include <cstdint>

namespace lg::compute {

struct SimulationControls {
    bool paused{false};
    bool step_once{false};
    bool reset_requested{false};
    std::uint32_t seed{1U};
    float fixed_dt{1.0F / 60.0F};
};

struct SimulationDebugCounters {
    std::uint32_t active_count{0U};
    std::uint32_t overflow_count{0U};
    std::uint32_t invalid_value_count{0U};
    std::uint32_t dispatch_group_count{0U};
};

struct SimulationStep {
    bool should_dispatch{true};
    bool reset_requested{false};
    float dt{1.0F / 60.0F};
    std::uint32_t seed{1U};
};

[[nodiscard]] SimulationControls
clamp_simulation_controls(SimulationControls controls) noexcept;
[[nodiscard]] SimulationStep
make_simulation_step(SimulationControls& controls) noexcept;
[[nodiscard]] SimulationDebugCounters
make_simulation_debug_counters(std::uint32_t active_count,
                               std::uint32_t overflow_count,
                               std::uint32_t invalid_value_count,
                               DispatchGroups groups) noexcept;

} // namespace lg::compute
