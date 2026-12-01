#include "spacetime/GeodesicLut.hpp"

#include "spacetime/Schwarzschild.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <stdexcept>

#include <glm/geometric.hpp>

namespace lg::spacetime {
namespace {

constexpr double horizon_radius = 1.0;
constexpr const char* geodesic_lut_magic = "LG_GEODESIC_LUT";

[[nodiscard]] double lerp(double a, double b, double t) noexcept
{
    return a + (b - a) * t;
}

[[nodiscard]] bool finite(double value) noexcept
{
    return std::isfinite(value);
}

[[nodiscard]] std::size_t entry_count(const GeodesicLutMetadata& metadata)
{
    return static_cast<std::size_t>(metadata.impact_samples) *
           static_cast<std::size_t>(metadata.distance_samples);
}

[[nodiscard]] GeodesicLutEntry unresolved_entry() noexcept
{
    return {.unresolved = 1.0F, .closest_approach = 1.0F};
}

[[nodiscard]] GeodesicLutEntry bake_entry(const GeodesicLutMetadata& metadata,
                                          double impact,
                                          double observer_distance)
{
    if (observer_distance <= horizon_radius) {
        return unresolved_entry();
    }

    const double redshift = std::sqrt(1.0 - horizon_radius / observer_distance);
    const double sine = impact / observer_distance * redshift;
    if (sine > 1.0) {
        return unresolved_entry();
    }

    const glm::dvec3 direction =
        sine <= 1.0e-12
            ? glm::dvec3{-1.0, 0.0, 0.0}
            : glm::dvec3{
                  -std::sqrt(std::max(1.0 - sine * sine, 0.0)), sine, 0.0};
    const auto trace =
        trace_schwarzschild_ray({observer_distance, 0.0, 0.0},
                                direction,
                                SchwarzschildSettings{
                                    .horizon_radius = horizon_radius,
                                    .escape_radius = observer_distance,
                                    .step_length = metadata.integration_step,
                                    .max_steps = metadata.max_steps,
                                });

    return {
        .capture =
            trace.status == SchwarzschildTraceStatus::captured ? 1.0F : 0.0F,
        .unresolved =
            trace.status == SchwarzschildTraceStatus::unresolved ? 1.0F : 0.0F,
        .deflection_radians = static_cast<float>(trace.deflection_radians),
        .closest_approach = static_cast<float>(trace.closest_approach),
        .escape_radial_component = static_cast<float>(trace.escape_direction.x),
        .escape_tangent_component =
            static_cast<float>(trace.escape_direction.y),
        .step_count = static_cast<float>(trace.steps),
        .invariant_error = static_cast<float>(trace.max_invariant_error),
    };
}

void require_valid_lut(const GeodesicLut& lut)
{
    const auto diagnostics = validate_geodesic_lut_metadata(lut.metadata);
    if (!diagnostics.empty()) {
        throw std::invalid_argument("Invalid geodesic LUT metadata: " +
                                    diagnostics.front());
    }
    if (lut.entries.size() != entry_count(lut.metadata)) {
        throw std::invalid_argument(
            "Geodesic LUT entry count does not match metadata.");
    }
    for (const auto& entry : lut.entries) {
        if (!geodesic_lut_entry_is_finite(entry)) {
            throw std::invalid_argument(
                "Geodesic LUT contains a non-finite entry.");
        }
    }
}

} // namespace

std::vector<std::string>
validate_geodesic_lut_metadata(const GeodesicLutMetadata& metadata)
{
    std::vector<std::string> diagnostics{};
    if (metadata.version != geodesic_lut_version) {
        diagnostics.emplace_back("version mismatch");
    }
    if (metadata.impact_samples == 0U || metadata.distance_samples == 0U) {
        diagnostics.emplace_back("sample dimensions must be non-zero");
    }
    if (metadata.impact_samples > 4096U || metadata.distance_samples > 4096U) {
        diagnostics.emplace_back("sample dimensions are unreasonably large");
    }
    if (!finite(metadata.min_impact) || !finite(metadata.max_impact) ||
        metadata.min_impact < 0.0 ||
        metadata.min_impact >= metadata.max_impact) {
        diagnostics.emplace_back("impact range is invalid");
    }
    if (!finite(metadata.min_distance) || !finite(metadata.max_distance) ||
        metadata.min_distance <= horizon_radius ||
        metadata.min_distance >= metadata.max_distance) {
        diagnostics.emplace_back("observer distance range is invalid");
    }
    if (!finite(metadata.integration_step) ||
        metadata.integration_step < 0.00001 ||
        metadata.integration_step > 0.05) {
        diagnostics.emplace_back("integration step is invalid");
    }
    if (metadata.max_steps == 0U || metadata.max_steps > 1000000U) {
        diagnostics.emplace_back("integration step count is invalid");
    }
    return diagnostics;
}

bool geodesic_lut_entry_is_finite(const GeodesicLutEntry& entry) noexcept
{
    return std::isfinite(entry.capture) && std::isfinite(entry.unresolved) &&
           std::isfinite(entry.deflection_radians) &&
           std::isfinite(entry.closest_approach) &&
           std::isfinite(entry.escape_radial_component) &&
           std::isfinite(entry.escape_tangent_component) &&
           std::isfinite(entry.step_count) &&
           std::isfinite(entry.invariant_error);
}

const GeodesicLutEntry& geodesic_lut_entry(const GeodesicLut& lut,
                                           std::uint32_t impact_index,
                                           std::uint32_t distance_index)
{
    if (impact_index >= lut.metadata.impact_samples ||
        distance_index >= lut.metadata.distance_samples) {
        throw std::out_of_range("Geodesic LUT index is out of range.");
    }
    return lut.entries[static_cast<std::size_t>(distance_index) *
                           lut.metadata.impact_samples +
                       impact_index];
}

GeodesicLut bake_schwarzschild_geodesic_lut(const GeodesicLutMetadata& metadata)
{
    const auto diagnostics = validate_geodesic_lut_metadata(metadata);
    if (!diagnostics.empty()) {
        throw std::invalid_argument("Invalid geodesic LUT metadata: " +
                                    diagnostics.front());
    }

    GeodesicLut lut{.metadata = metadata};
    lut.entries.reserve(entry_count(metadata));
    for (std::uint32_t distance_index = 0;
         distance_index < metadata.distance_samples;
         ++distance_index) {
        const double distance_t =
            metadata.distance_samples == 1U
                ? 0.0
                : static_cast<double>(distance_index) /
                      static_cast<double>(metadata.distance_samples - 1U);
        const double distance =
            lerp(metadata.min_distance, metadata.max_distance, distance_t);
        for (std::uint32_t impact_index = 0;
             impact_index < metadata.impact_samples;
             ++impact_index) {
            const double impact_t =
                metadata.impact_samples == 1U
                    ? 0.0
                    : static_cast<double>(impact_index) /
                          static_cast<double>(metadata.impact_samples - 1U);
            const double impact =
                lerp(metadata.min_impact, metadata.max_impact, impact_t);
            lut.entries.push_back(bake_entry(metadata, impact, distance));
        }
    }
    return lut;
}

GeodesicLut make_tiny_geodesic_lut(const GeodesicLutMetadata& metadata)
{
    return bake_schwarzschild_geodesic_lut(metadata);
}

void write_geodesic_lut(const GeodesicLut& lut,
                        const std::filesystem::path& path)
{
    require_valid_lut(lut);
    std::ofstream output{path};
    if (!output) {
        throw std::runtime_error("Failed to write geodesic LUT: " +
                                 path.string());
    }
    output << std::setprecision(17);
    const auto& metadata = lut.metadata;
    output << geodesic_lut_magic << ' ' << metadata.version << '\n';
    output << metadata.impact_samples << ' ' << metadata.distance_samples
           << '\n';
    output << metadata.min_impact << ' ' << metadata.max_impact << '\n';
    output << metadata.min_distance << ' ' << metadata.max_distance << '\n';
    output << metadata.integration_step << ' ' << metadata.max_steps << '\n';
    for (const auto& entry : lut.entries) {
        output << entry.capture << ' ' << entry.unresolved << ' '
               << entry.deflection_radians << ' ' << entry.closest_approach
               << ' ' << entry.escape_radial_component << ' '
               << entry.escape_tangent_component << ' ' << entry.step_count
               << ' ' << entry.invariant_error << '\n';
    }
}

GeodesicLut read_geodesic_lut(const std::filesystem::path& path)
{
    std::ifstream input{path};
    if (!input) {
        throw std::runtime_error("Failed to read geodesic LUT: " +
                                 path.string());
    }
    std::string magic{};
    GeodesicLut lut{};
    input >> magic >> lut.metadata.version;
    if (magic != geodesic_lut_magic) {
        throw std::runtime_error("Invalid geodesic LUT header: " +
                                 path.string());
    }
    auto& metadata = lut.metadata;
    input >> metadata.impact_samples >> metadata.distance_samples;
    input >> metadata.min_impact >> metadata.max_impact;
    input >> metadata.min_distance >> metadata.max_distance;
    input >> metadata.integration_step >> metadata.max_steps;
    const auto diagnostics = validate_geodesic_lut_metadata(metadata);
    if (!diagnostics.empty()) {
        throw std::runtime_error("Invalid geodesic LUT metadata: " +
                                 diagnostics.front());
    }

    lut.entries.resize(entry_count(metadata));
    for (auto& entry : lut.entries) {
        input >> entry.capture >> entry.unresolved >>
            entry.deflection_radians >> entry.closest_approach >>
            entry.escape_radial_component >> entry.escape_tangent_component >>
            entry.step_count >> entry.invariant_error;
    }
    if (!input) {
        throw std::runtime_error("Geodesic LUT is truncated: " + path.string());
    }
    require_valid_lut(lut);
    return lut;
}

} // namespace lg::spacetime
