#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace lg::spacetime {

enum class TovSolveStatus : std::uint32_t {
    converged,
    max_steps,
    invalid_state,
    compactness_limit,
};

struct EquationOfState {
    std::string name{"polytrope"};
    double stiffness{0.8};
    double gamma{2.0};
};

struct TovSample {
    double radius{0.0};
    double density{0.0};
    double pressure{0.0};
    double enclosed_mass{0.0};
};

struct TovProfile {
    EquationOfState eos{};
    std::vector<TovSample> samples{};
    TovSolveStatus status{TovSolveStatus::invalid_state};
    double surface_radius{0.0};
    double gravitational_mass{0.0};
    double compactness{0.0};
};

struct TovSettings {
    double central_density{1.0};
    double radius_step{0.002};
    double surface_pressure{1.0e-6};
    std::uint32_t max_steps{8192U};
    EquationOfState eos{};
};

[[nodiscard]] TovSettings clamp_tov_settings(TovSettings settings) noexcept;
[[nodiscard]] TovProfile solve_tov_profile(const TovSettings& settings);
void write_tov_profile(const TovProfile& profile,
                       const std::filesystem::path& path);
[[nodiscard]] TovProfile read_tov_profile(const std::filesystem::path& path);
[[nodiscard]] bool tov_profile_is_monotonic(const TovProfile& profile) noexcept;

} // namespace lg::spacetime
