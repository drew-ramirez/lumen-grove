#include "spacetime/AccretionDisk.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include <glm/geometric.hpp>

namespace lg::spacetime {
namespace {

constexpr double orbital_cycles_per_second{0.16};
constexpr double minimum_orbit_radius{1.001};
constexpr double maximum_orbital_speed{0.95};

[[nodiscard]] std::uint32_t
hash_lattice(std::uint32_t x, std::uint32_t y, std::uint32_t z) noexcept
{
    std::uint32_t value =
        x * 0x8da6b343U ^ y * 0xd8163841U ^ z * 0xcb1ab31fU ^ 0x9e3779b9U;
    value ^= value >> 16U;
    value *= 0x7feb352dU;
    value ^= value >> 15U;
    value *= 0x846ca68bU;
    value ^= value >> 16U;
    return value;
}

[[nodiscard]] double
lattice_value(std::uint32_t x, std::uint32_t y, std::uint32_t z) noexcept
{
    return static_cast<double>(hash_lattice(x, y, z)) /
           static_cast<double>(UINT32_MAX);
}

[[nodiscard]] double smooth_interpolation(double value) noexcept
{
    return value * value * (3.0 - 2.0 * value);
}

[[nodiscard]] double interpolate(double a, double b, double t) noexcept
{
    return a + (b - a) * t;
}

[[nodiscard]] double periodic_value_noise(glm::dvec3 coordinates,
                                          std::uint32_t period) noexcept
{
    const glm::dvec3 wrapped{
        coordinates.x - std::floor(coordinates.x),
        coordinates.y - std::floor(coordinates.y),
        coordinates.z - std::floor(coordinates.z),
    };
    const glm::dvec3 scaled = wrapped * static_cast<double>(period);
    const glm::uvec3 lower{
        static_cast<std::uint32_t>(std::floor(scaled.x)) % period,
        static_cast<std::uint32_t>(std::floor(scaled.y)) % period,
        static_cast<std::uint32_t>(std::floor(scaled.z)) % period,
    };
    const glm::uvec3 upper{(lower.x + 1U) % period,
                           (lower.y + 1U) % period,
                           (lower.z + 1U) % period};
    const glm::dvec3 fraction{
        smooth_interpolation(scaled.x - std::floor(scaled.x)),
        smooth_interpolation(scaled.y - std::floor(scaled.y)),
        smooth_interpolation(scaled.z - std::floor(scaled.z)),
    };

    const double x00 = interpolate(lattice_value(lower.x, lower.y, lower.z),
                                   lattice_value(upper.x, lower.y, lower.z),
                                   fraction.x);
    const double x10 = interpolate(lattice_value(lower.x, upper.y, lower.z),
                                   lattice_value(upper.x, upper.y, lower.z),
                                   fraction.x);
    const double x01 = interpolate(lattice_value(lower.x, lower.y, upper.z),
                                   lattice_value(upper.x, lower.y, upper.z),
                                   fraction.x);
    const double x11 = interpolate(lattice_value(lower.x, upper.y, upper.z),
                                   lattice_value(upper.x, upper.y, upper.z),
                                   fraction.x);
    return interpolate(interpolate(x00, x10, fraction.y),
                       interpolate(x01, x11, fraction.y),
                       fraction.z);
}

} // namespace

AccretionDiskSettings
clamp_accretion_disk_settings(AccretionDiskSettings settings) noexcept
{
    settings.inner_radius = std::clamp(settings.inner_radius, 0.05, 128.0);
    settings.outer_radius =
        std::clamp(settings.outer_radius, settings.inner_radius + 0.01, 256.0);
    settings.opacity = std::clamp(settings.opacity, 0.0, 1.0);
    settings.brightness = std::clamp(settings.brightness, 0.0, 64.0);
    settings.temperature = std::clamp(settings.temperature, 0.0, 1.0);
    return settings;
}

std::optional<AccretionDiskHit>
intersect_accretion_disk(glm::dvec3 origin,
                         glm::dvec3 direction,
                         const AccretionDiskSettings& raw_settings) noexcept
{
    const auto settings = clamp_accretion_disk_settings(raw_settings);
    const glm::dvec3 ray = glm::normalize(direction);
    if (std::abs(ray.y) < 1.0e-9) {
        return std::nullopt;
    }

    const double t = -origin.y / ray.y;
    if (t <= 0.0) {
        return std::nullopt;
    }

    const glm::dvec3 position = origin + ray * t;
    const double radius =
        std::sqrt(position.x * position.x + position.z * position.z);
    if (radius < settings.inner_radius || radius > settings.outer_radius) {
        return std::nullopt;
    }

    return AccretionDiskHit{
        .position = position,
        .radius = radius,
        .normalized_radius = (radius - settings.inner_radius) /
                             (settings.outer_radius - settings.inner_radius),
    };
}

glm::dvec3
accretion_disk_emission(const AccretionDiskHit& hit,
                        const AccretionDiskSettings& raw_settings) noexcept
{
    const auto settings = clamp_accretion_disk_settings(raw_settings);
    const double hot = 1.0 - std::clamp(hit.normalized_radius, 0.0, 1.0);
    const glm::dvec3 cool_color{0.95, 0.24, 0.05};
    const glm::dvec3 hot_color{1.0, 0.92, 0.55};
    const glm::dvec3 color = cool_color * (1.0 - settings.temperature) +
                             hot_color * settings.temperature;
    return color * settings.brightness * settings.opacity * (0.35 + hot);
}

AccretionDiskMaterialCoordinates accretion_disk_material_coordinates(
    AccretionDiskMaterialCoordinates coordinates,
    AccretionDiskFlow flow) noexcept
{
    const double radius = std::max(coordinates.radius, minimum_orbit_radius);
    const double speed = std::clamp(flow.flow_speed, 0.0, 4.0);
    const double elapsed = std::max(flow.time_seconds, 0.0);
    const double orbital_phase =
        elapsed * speed * orbital_cycles_per_second / std::pow(radius, 1.5);
    const double inflow = elapsed * speed *
                          std::clamp(flow.radial_inflow_speed, 0.0, 0.05) *
                          std::sqrt(3.0 / radius);
    coordinates.azimuth_cycles -= orbital_phase;
    coordinates.radius += inflow;
    return coordinates;
}

double accretion_disk_frequency_shift(double radius,
                                      double photon_azimuthal_cosine) noexcept
{
    const double safe_radius = std::max(radius, minimum_orbit_radius);
    const double velocity =
        std::min(std::sqrt(0.5 / std::max(safe_radius - 1.0, 0.001)),
                 maximum_orbital_speed);
    const double gamma = 1.0 / std::sqrt(1.0 - velocity * velocity);
    const double gravitational = std::sqrt(1.0 - 1.0 / safe_radius);
    const double cosine = std::clamp(photon_azimuthal_cosine, -1.0, 1.0);
    return gravitational / std::max(gamma * (1.0 - velocity * cosine), 0.05);
}

double periodic_accretion_disk_noise(glm::dvec3 coordinates) noexcept
{
    const double coarse = periodic_value_noise(coordinates, 4U);
    const double medium = periodic_value_noise(coordinates, 8U);
    const double detail = periodic_value_noise(coordinates, 16U);
    return std::clamp(coarse * 0.55 + medium * 0.3 + detail * 0.15, 0.0, 1.0);
}

} // namespace lg::spacetime
