#pragma once

#include <optional>

#include <glm/vec3.hpp>

namespace lg::spacetime {

struct AccretionDiskSettings {
    double inner_radius{2.2};
    double outer_radius{8.0};
    double opacity{0.85};
    double brightness{1.8};
    double temperature{0.65};
};

struct AccretionDiskHit {
    glm::dvec3 position{0.0};
    double radius{0.0};
    double normalized_radius{0.0};
};

struct AccretionDiskMaterialCoordinates {
    double azimuth_cycles{0.0};
    double radius{0.0};
    double height{0.0};
};

struct AccretionDiskFlow {
    double time_seconds{0.0};
    double flow_speed{1.0};
    double radial_inflow_speed{0.006};
};

[[nodiscard]] AccretionDiskSettings
clamp_accretion_disk_settings(AccretionDiskSettings settings) noexcept;
[[nodiscard]] std::optional<AccretionDiskHit>
intersect_accretion_disk(glm::dvec3 origin,
                         glm::dvec3 direction,
                         const AccretionDiskSettings& settings) noexcept;
[[nodiscard]] glm::dvec3
accretion_disk_emission(const AccretionDiskHit& hit,
                        const AccretionDiskSettings& settings) noexcept;
[[nodiscard]] AccretionDiskMaterialCoordinates
accretion_disk_material_coordinates(
    AccretionDiskMaterialCoordinates coordinates,
    AccretionDiskFlow flow) noexcept;
[[nodiscard]] double
accretion_disk_frequency_shift(double radius,
                               double photon_azimuthal_cosine) noexcept;
[[nodiscard]] double
periodic_accretion_disk_noise(glm::dvec3 coordinates) noexcept;

} // namespace lg::spacetime
