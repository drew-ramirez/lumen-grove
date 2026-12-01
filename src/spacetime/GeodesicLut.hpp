#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace lg::spacetime {

inline constexpr std::uint32_t geodesic_lut_version = 3U;

struct GeodesicLutMetadata {
    std::uint32_t version{geodesic_lut_version};
    std::uint32_t impact_samples{0U};
    std::uint32_t distance_samples{0U};
    double min_impact{0.0};
    double max_impact{0.0};
    double min_distance{0.0};
    double max_distance{0.0};
    double integration_step{0.002};
    std::uint32_t max_steps{20000U};
};

struct GeodesicLutEntry {
    float capture{0.0F};
    float unresolved{0.0F};
    float deflection_radians{0.0F};
    float closest_approach{0.0F};
    float escape_radial_component{0.0F};
    float escape_tangent_component{0.0F};
    float step_count{0.0F};
    float invariant_error{0.0F};

    bool operator==(const GeodesicLutEntry&) const = default;
};

struct GeodesicLut {
    GeodesicLutMetadata metadata{};
    std::vector<GeodesicLutEntry> entries{};
};

[[nodiscard]] std::vector<std::string>
validate_geodesic_lut_metadata(const GeodesicLutMetadata& metadata);
[[nodiscard]] bool
geodesic_lut_entry_is_finite(const GeodesicLutEntry& entry) noexcept;
[[nodiscard]] const GeodesicLutEntry&
geodesic_lut_entry(const GeodesicLut& lut,
                   std::uint32_t impact_index,
                   std::uint32_t distance_index);
[[nodiscard]] GeodesicLut
bake_schwarzschild_geodesic_lut(const GeodesicLutMetadata& metadata);
[[nodiscard]] GeodesicLut
make_tiny_geodesic_lut(const GeodesicLutMetadata& metadata);
void write_geodesic_lut(const GeodesicLut& lut,
                        const std::filesystem::path& path);
[[nodiscard]] GeodesicLut read_geodesic_lut(const std::filesystem::path& path);

} // namespace lg::spacetime
