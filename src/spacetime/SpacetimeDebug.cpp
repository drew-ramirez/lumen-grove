#include "spacetime/SpacetimeDebug.hpp"

#include <fstream>
#include <stdexcept>

namespace lg::spacetime {

void write_trace_csv(const SpacetimeTrace& trace,
                     const std::filesystem::path& path)
{
    std::ofstream file{path};
    if (!file) {
        throw std::runtime_error("Failed to write spacetime trace: " +
                                 path.string());
    }
    file << "parameter,x,y,z\n";
    for (const auto& point : trace.points) {
        file << point.parameter << ',' << point.position.x << ','
             << point.position.y << ',' << point.position.z << '\n';
    }
}

} // namespace lg::spacetime
