#pragma once

#include <filesystem>
#include <vector>

#include <glm/vec3.hpp>

namespace lg::spacetime {

struct SpacetimeTracePoint {
    glm::dvec3 position{0.0};
    double parameter{0.0};
};

struct SpacetimeTrace {
    std::vector<SpacetimeTracePoint> points{};
};

void write_trace_csv(const SpacetimeTrace& trace,
                     const std::filesystem::path& path);

} // namespace lg::spacetime
