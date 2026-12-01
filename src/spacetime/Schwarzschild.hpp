#pragma once

#include <cstdint>
#include <vector>

#include <glm/vec3.hpp>

namespace lg::spacetime {

enum class SchwarzschildTraceStatus : std::uint32_t {
    captured,
    escaped,
    unresolved,
};

struct SchwarzschildSettings {
    double mass{1.0};
    double horizon_radius{2.0};
    double escape_radius{80.0};
    double step_length{0.003};
    std::uint32_t max_steps{4096U};
    bool record_trajectory{false};
    std::uint32_t trajectory_stride{8U};
};

struct SchwarzschildTrajectorySegment {
    glm::dvec3 start{0.0};
    glm::dvec3 end{0.0};
};

struct SchwarzschildTraceResult {
    SchwarzschildTraceStatus status{SchwarzschildTraceStatus::unresolved};
    bool hit_horizon{false};
    bool escaped{false};
    double closest_approach{0.0};
    double deflection_radians{0.0};
    double impact_parameter{0.0};
    double max_invariant_error{0.0};
    glm::dvec3 escape_direction{0.0, 0.0, 1.0};
    std::uint32_t steps{0U};
    std::vector<SchwarzschildTrajectorySegment> trajectory{};
};

[[nodiscard]] SchwarzschildSettings
clamp_schwarzschild_settings(SchwarzschildSettings settings) noexcept;
[[nodiscard]] SchwarzschildTraceResult
trace_schwarzschild_ray(glm::dvec3 origin,
                        glm::dvec3 direction,
                        const SchwarzschildSettings& settings);
[[nodiscard]] glm::dvec3 schwarzschild_sky_color(glm::dvec3 direction) noexcept;

} // namespace lg::spacetime
