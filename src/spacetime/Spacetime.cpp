#include "spacetime/Spacetime.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec4.hpp>

namespace lg::spacetime {
namespace {

[[noreturn]] void throw_preset_error(const std::filesystem::path& path,
                                     std::string_view field)
{
    throw std::runtime_error("Invalid spacetime black hole preset '" +
                             path.string() + "': missing or malformed field '" +
                             std::string{field} + "'.");
}

[[nodiscard]] std::size_t value_offset(std::string_view json,
                                       std::string_view key,
                                       const std::filesystem::path& path)
{
    const std::string token = "\"" + std::string{key} + "\"";
    const auto key_offset = json.find(token);
    if (key_offset == std::string_view::npos) {
        throw_preset_error(path, key);
    }
    const auto colon = json.find(':', key_offset + token.size());
    if (colon == std::string_view::npos) {
        throw_preset_error(path, key);
    }
    const auto value = json.find_first_not_of(" \t\r\n", colon + 1U);
    if (value == std::string_view::npos) {
        throw_preset_error(path, key);
    }
    return value;
}

[[nodiscard]] float parse_float(std::string_view json,
                                std::string_view key,
                                const std::filesystem::path& path)
{
    const auto offset = value_offset(json, key, path);
    const std::string tail{json.substr(offset)};
    char* end = nullptr;
    const float value = std::strtof(tail.c_str(), &end);
    if (end == tail.c_str() || !std::isfinite(value)) {
        throw_preset_error(path, key);
    }
    return value;
}

[[nodiscard]] std::uint32_t parse_uint(std::string_view json,
                                       std::string_view key,
                                       const std::filesystem::path& path)
{
    const float value = parse_float(json, key, path);
    if (value < 0.0F || std::floor(value) != value) {
        throw_preset_error(path, key);
    }
    return static_cast<std::uint32_t>(value);
}

[[nodiscard]] bool parse_bool(std::string_view json,
                              std::string_view key,
                              const std::filesystem::path& path)
{
    const auto offset = value_offset(json, key, path);
    if (json.substr(offset, 4U) == "true") {
        return true;
    }
    if (json.substr(offset, 5U) == "false") {
        return false;
    }
    throw_preset_error(path, key);
}

[[nodiscard]] std::string parse_string(std::string_view json,
                                       std::string_view key,
                                       const std::filesystem::path& path)
{
    const auto offset = value_offset(json, key, path);
    if (json[offset] != '"') {
        throw_preset_error(path, key);
    }
    const auto end = json.find('"', offset + 1U);
    if (end == std::string_view::npos) {
        throw_preset_error(path, key);
    }
    return std::string{json.substr(offset + 1U, end - offset - 1U)};
}

[[nodiscard]] glm::vec3 parse_vec3(std::string_view json,
                                   std::string_view key,
                                   const std::filesystem::path& path)
{
    auto offset = value_offset(json, key, path);
    if (json[offset] != '[') {
        throw_preset_error(path, key);
    }
    glm::vec3 result{};
    for (int component = 0; component < 3; ++component) {
        offset = json.find_first_not_of("[ ,\t\r\n", offset);
        if (offset == std::string_view::npos) {
            throw_preset_error(path, key);
        }
        const std::string tail{json.substr(offset)};
        char* end = nullptr;
        const float value = std::strtof(tail.c_str(), &end);
        if (end == tail.c_str() || !std::isfinite(value)) {
            throw_preset_error(path, key);
        }
        result[component] = value;
        offset += static_cast<std::size_t>(end - tail.c_str());
    }
    if (json.find(']', offset) == std::string_view::npos) {
        throw_preset_error(path, key);
    }
    return result;
}

[[nodiscard]] SpacetimeDebugMode
parse_debug_mode(std::string_view value, const std::filesystem::path& path)
{
    if (value == "beauty") {
        return SpacetimeDebugMode::beauty;
    }
    if (value == "escape") {
        return SpacetimeDebugMode::escape;
    }
    if (value == "horizon-hit") {
        return SpacetimeDebugMode::horizon_hit;
    }
    if (value == "step-count") {
        return SpacetimeDebugMode::step_count;
    }
    if (value == "disk-hit-mask") {
        return SpacetimeDebugMode::disk_hit_mask;
    }
    if (value == "integrator-branch") {
        return SpacetimeDebugMode::integrator_branch;
    }
    if (value == "orbit-error") {
        return SpacetimeDebugMode::orbit_error;
    }
    if (value == "disk-image-order") {
        return SpacetimeDebugMode::disk_image_order;
    }
    if (value == "unresolved-samples") {
        return SpacetimeDebugMode::unresolved_samples;
    }
    if (value == "orbital-velocity") {
        return SpacetimeDebugMode::orbital_velocity;
    }
    if (value == "neutron-density") {
        return SpacetimeDebugMode::neutron_density;
    }
    if (value == "neutron-pressure") {
        return SpacetimeDebugMode::neutron_pressure;
    }
    if (value == "neutron-mass") {
        return SpacetimeDebugMode::neutron_mass_profile;
    }
    throw_preset_error(path, "debugMode");
}

[[nodiscard]] SpacetimeQualityMode
parse_quality_mode(std::string_view value, const std::filesystem::path& path)
{
    if (value == "low") {
        return SpacetimeQualityMode::low;
    }
    if (value == "balanced") {
        return SpacetimeQualityMode::balanced;
    }
    if (value == "high") {
        return SpacetimeQualityMode::high;
    }
    throw_preset_error(path, "quality");
}

} // namespace

SpacetimeDemoMode parse_spacetime_demo_mode(std::string_view text)
{
    if (text == "none") {
        return SpacetimeDemoMode::none;
    }
    if (text == "lensing") {
        return SpacetimeDemoMode::lensing;
    }
    if (text == "blackhole") {
        return SpacetimeDemoMode::blackhole;
    }
    if (text == "nbody") {
        return SpacetimeDemoMode::nbody;
    }
    if (text == "neutron-star") {
        return SpacetimeDemoMode::neutron_star;
    }
    throw std::invalid_argument(
        "--spacetime expects none, lensing, blackhole, nbody, or "
        "neutron-star.");
}

std::string_view spacetime_demo_mode_name(SpacetimeDemoMode mode) noexcept
{
    switch (mode) {
    case SpacetimeDemoMode::none:
        return "none";
    case SpacetimeDemoMode::lensing:
        return "lensing";
    case SpacetimeDemoMode::blackhole:
        return "blackhole";
    case SpacetimeDemoMode::nbody:
        return "nbody";
    case SpacetimeDemoMode::neutron_star:
        return "neutron-star";
    }
    return "none";
}

std::string_view spacetime_debug_mode_name(SpacetimeDebugMode mode) noexcept
{
    switch (mode) {
    case SpacetimeDebugMode::beauty:
        return "beauty";
    case SpacetimeDebugMode::escape:
        return "escape";
    case SpacetimeDebugMode::horizon_hit:
        return "horizon-hit";
    case SpacetimeDebugMode::step_count:
        return "step-count";
    case SpacetimeDebugMode::disk_hit_mask:
        return "disk-hit-mask";
    case SpacetimeDebugMode::field_grid:
        return "field-grid";
    case SpacetimeDebugMode::integrator_branch:
        return "integrator-branch";
    case SpacetimeDebugMode::orbit_error:
        return "orbit-error";
    case SpacetimeDebugMode::disk_image_order:
        return "disk-image-order";
    case SpacetimeDebugMode::unresolved_samples:
        return "unresolved-samples";
    case SpacetimeDebugMode::orbital_velocity:
        return "orbital-velocity";
    case SpacetimeDebugMode::neutron_density:
        return "neutron-density";
    case SpacetimeDebugMode::neutron_pressure:
        return "neutron-pressure";
    case SpacetimeDebugMode::neutron_mass_profile:
        return "neutron-mass";
    }
    return "beauty";
}

SpacetimeQualityProfile
spacetime_quality_profile(SpacetimeQualityMode mode) noexcept
{
    switch (mode) {
    case SpacetimeQualityMode::low:
        return {.max_steps = 256U,
                .min_delta_phi = 0.012F,
                .max_delta_phi = 0.040F};
    case SpacetimeQualityMode::balanced:
        return {.max_steps = 512U,
                .min_delta_phi = 0.006F,
                .max_delta_phi = 0.025F};
    case SpacetimeQualityMode::high:
        return {.max_steps = 1024U,
                .min_delta_phi = 0.003F,
                .max_delta_phi = 0.015F};
    }
    return {};
}

std::filesystem::path spacetime_black_hole_preset_path()
{
    return std::filesystem::path{LG_SOURCE_DIR} /
           "data/renderer_presets/spacetime_blackhole.json";
}

SpacetimeBlackHolePreset
load_spacetime_black_hole_preset(const std::filesystem::path& path)
{
    std::ifstream input{path, std::ios::binary};
    if (!input) {
        throw std::runtime_error(
            "Failed to open spacetime black hole preset: " + path.string());
    }
    const std::string json{std::istreambuf_iterator<char>{input},
                           std::istreambuf_iterator<char>{}};
    if (parse_uint(json, "version", path) != 4U ||
        parse_string(json, "mode", path) != "blackhole") {
        throw_preset_error(path, "version/mode");
    }

    SpacetimeBlackHolePreset preset{};
    auto& settings = preset.settings;
    settings.mode = SpacetimeDemoMode::blackhole;
    settings.debug_mode =
        parse_debug_mode(parse_string(json, "debugMode", path), path);
    preset.quality =
        parse_quality_mode(parse_string(json, "quality", path), path);
    settings.quality_mode = preset.quality;
    preset.camera_position = parse_vec3(json, "cameraPosition", path);
    preset.black_hole_position = parse_vec3(json, "blackHolePosition", path);
    preset.black_hole_world_radius =
        parse_float(json, "blackHoleWorldRadius", path);
    preset.disk_normal = parse_vec3(json, "diskNormal", path);
    settings.mass = parse_float(json, "mass", path);
    settings.radius = parse_float(json, "radius", path);
    settings.disk_inner_radius = parse_float(json, "diskInnerRadius", path);
    settings.disk_outer_radius = parse_float(json, "diskOuterRadius", path);
    settings.disk_brightness = parse_float(json, "diskBrightness", path);
    settings.disk_density = parse_float(json, "diskDensity", path);
    settings.disk_scale_height = parse_float(json, "diskScaleHeight", path);
    settings.disk_extinction = parse_float(json, "diskExtinction", path);
    settings.disk_turbulence = parse_float(json, "diskTurbulence", path);
    settings.disk_flow_speed = parse_float(json, "diskFlowSpeed", path);
    settings.disk_radial_inflow_speed =
        parse_float(json, "diskRadialInflowSpeed", path);
    settings.disk_turbulence_evolution_speed =
        parse_float(json, "diskTurbulenceEvolutionSpeed", path);
    settings.fov_degrees = parse_float(json, "fovDegrees", path);
    settings.disk_inclination = parse_float(json, "diskInclination", path);
    settings.ring_brightness = parse_float(json, "ringBrightness", path);
    settings.starfield_brightness =
        parse_float(json, "starfieldBrightness", path);
    settings.lensing_strength = parse_float(json, "lensingStrength", path);
    settings.camera_distance = parse_float(json, "cameraDistance", path);
    settings.observer_velocity = parse_float(json, "observerVelocity", path);
    settings.kerr_spin = parse_float(json, "kerrSpin", path);
    settings.use_geodesic_lut = parse_bool(json, "useGeodesicLut", path);
    settings.redshift_enabled = parse_bool(json, "redshiftEnabled", path);
    settings.doppler_enabled = parse_bool(json, "dopplerEnabled", path);
    preset.inner_color = parse_vec3(json, "innerColor", path);
    preset.middle_color = parse_vec3(json, "middleColor", path);
    preset.outer_color = parse_vec3(json, "outerColor", path);
    preset.sky_tint = parse_vec3(json, "skyTint", path);
    preset.exposure = parse_float(json, "exposure", path);
    preset.bloom_intensity = parse_float(json, "bloomIntensity", path);

    if (preset.black_hole_world_radius <= 0.0F ||
        glm::length(preset.disk_normal) < 0.001F) {
        throw_preset_error(path, "blackHoleWorldRadius/diskNormal");
    }
    preset.disk_normal = glm::normalize(preset.disk_normal);
    preset.settings = clamp_spacetime_settings(settings);
    preset.exposure = std::clamp(preset.exposure, 0.05F, 8.0F);
    preset.bloom_intensity = std::clamp(preset.bloom_intensity, 0.0F, 4.0F);
    return preset;
}

SpacetimeSettings make_spacetime_demo_settings(SpacetimeDemoMode mode)
{
    if (mode == SpacetimeDemoMode::blackhole) {
        return load_spacetime_black_hole_preset(
                   spacetime_black_hole_preset_path())
            .settings;
    }
    SpacetimeSettings settings{};
    settings.mode = mode;
    return clamp_spacetime_settings(settings);
}

SpacetimeSettings clamp_spacetime_settings(SpacetimeSettings settings) noexcept
{
    settings.mass = std::clamp(settings.mass, 0.001F, 64.0F);
    settings.radius = std::clamp(settings.radius, 0.05F, 64.0F);
    settings.disk_inner_radius =
        std::clamp(settings.disk_inner_radius, 0.05F, 128.0F);
    settings.disk_outer_radius = std::clamp(
        settings.disk_outer_radius, settings.disk_inner_radius + 0.01F, 256.0F);
    settings.disk_brightness =
        std::clamp(settings.disk_brightness, 0.0F, 64.0F);
    settings.disk_density = std::clamp(settings.disk_density, 0.0F, 16.0F);
    settings.disk_scale_height =
        std::clamp(settings.disk_scale_height, 0.01F, 4.0F);
    settings.disk_extinction =
        std::clamp(settings.disk_extinction, 0.0F, 32.0F);
    settings.disk_turbulence = std::clamp(settings.disk_turbulence, 0.0F, 4.0F);
    settings.disk_flow_speed = std::clamp(settings.disk_flow_speed, 0.0F, 4.0F);
    settings.disk_radial_inflow_speed =
        std::clamp(settings.disk_radial_inflow_speed, 0.0F, 0.05F);
    settings.disk_turbulence_evolution_speed =
        std::clamp(settings.disk_turbulence_evolution_speed, 0.0F, 1.0F);
    settings.fov_degrees = std::clamp(settings.fov_degrees, 20.0F, 95.0F);
    settings.disk_inclination =
        std::clamp(settings.disk_inclination, -1.25F, 1.25F);
    settings.ring_brightness =
        std::clamp(settings.ring_brightness, 0.0F, 12.0F);
    settings.starfield_brightness =
        std::clamp(settings.starfield_brightness, 0.0F, 4.0F);
    settings.lensing_strength =
        std::clamp(settings.lensing_strength, 0.0F, 4.0F);
    settings.lensing_einstein_radius =
        std::clamp(settings.lensing_einstein_radius, 0.0F, 1.0F);
    settings.lensing_external_shear =
        std::clamp(settings.lensing_external_shear, -0.45F, 0.45F);
    settings.lensing_source_speed =
        std::clamp(settings.lensing_source_speed, 0.0F, 8.0F);
    settings.camera_distance =
        std::clamp(settings.camera_distance, 2.0F, 24.0F);
    settings.observer_velocity =
        std::clamp(settings.observer_velocity, -0.95F, 0.95F);
    settings.kerr_spin = std::clamp(settings.kerr_spin, -0.99F, 0.99F);
    settings.neutron_mass_solar =
        std::clamp(settings.neutron_mass_solar, 0.5F, 2.5F);
    settings.neutron_radius_km =
        std::clamp(settings.neutron_radius_km, 8.0F, 18.0F);
    settings.neutron_rotation_hz =
        std::clamp(settings.neutron_rotation_hz, 0.0F, 1000.0F);
    settings.neutron_magnetic_obliquity =
        std::clamp(settings.neutron_magnetic_obliquity, 0.0F, 1.5707963F);
    settings.neutron_hotspot_angle =
        std::clamp(settings.neutron_hotspot_angle, 0.02F, 0.8F);
    settings.neutron_field_brightness =
        std::clamp(settings.neutron_field_brightness, 0.0F, 8.0F);
    settings.neutron_beam_brightness =
        std::clamp(settings.neutron_beam_brightness, 0.0F, 8.0F);
    return settings;
}

bool is_spacetime_enabled(SpacetimeDemoMode mode) noexcept
{
    return mode != SpacetimeDemoMode::none;
}

SpacetimeLensProjection
project_spacetime_lens_object(const SpacetimeSettings& raw_settings,
                              glm::vec3 world_position,
                              float world_horizon_radius,
                              const glm::mat4& view,
                              const glm::mat4& projection,
                              const glm::mat4& view_projection) noexcept
{
    const auto settings = clamp_spacetime_settings(raw_settings);
    SpacetimeLensProjection result{};
    result.object_radius = std::max(std::abs(world_horizon_radius), 0.001F);

    const glm::vec4 world_center{world_position, 1.0F};
    const glm::vec4 view_center = view * world_center;
    result.view_distance =
        std::max(-view_center.z, result.object_radius * 2.0F);

    const glm::vec4 clip = view_projection * world_center;
    if (clip.w <= 0.0001F) {
        return result;
    }

    const glm::vec3 ndc = glm::vec3{clip} / clip.w;
    result.center_uv =
        glm::vec2{ndc.x * 0.5F + 0.5F, 1.0F - (ndc.y * 0.5F + 0.5F)};

    const float vertical_projection_scale =
        std::max(std::abs(projection[1][1]), 0.001F);
    const float projected_radius =
        result.object_radius * vertical_projection_scale /
        std::max(result.view_distance, 0.001F) * 0.5F;
    result.horizon_uv_radius = std::clamp(projected_radius, 0.012F, 0.18F);
    const float min_influence = result.horizon_uv_radius * 2.6F;
    const float disk_extent =
        std::clamp(settings.disk_outer_radius * 0.72F + 0.9F, 2.8F, 7.0F);
    result.influence_uv_radius = std::clamp(
        result.horizon_uv_radius * disk_extent, min_influence, 0.52F);

    const glm::mat4 world_from_view = glm::inverse(view);
    const glm::vec3 camera_position = glm::vec3{world_from_view[3]};
    const glm::vec3 world_up = glm::normalize(glm::vec3{world_from_view[1]});
    const glm::vec3 lens_forward =
        glm::normalize(world_position - camera_position);
    glm::vec3 lens_right = glm::cross(world_up, lens_forward);
    if (glm::length(lens_right) < 0.001F) {
        lens_right = glm::vec3{1.0F, 0.0F, 0.0F};
    } else {
        lens_right = glm::normalize(lens_right);
    }
    const glm::vec3 lens_up =
        glm::normalize(glm::cross(lens_forward, lens_right));
    const glm::vec3 world_disk_normal = glm::normalize(glm::vec3{
        0.0F,
        glm::cos(settings.disk_inclination),
        glm::sin(settings.disk_inclination),
    });
    result.disk_normal = glm::normalize(glm::vec3{
        glm::dot(world_disk_normal, lens_right),
        glm::dot(world_disk_normal, lens_up),
        glm::dot(world_disk_normal, lens_forward),
    });

    const bool depth_visible = ndc.z >= 0.0F && ndc.z <= 1.0F;
    const bool overlaps_viewport =
        result.center_uv.x >= -result.influence_uv_radius &&
        result.center_uv.x <= 1.0F + result.influence_uv_radius &&
        result.center_uv.y >= -result.influence_uv_radius &&
        result.center_uv.y <= 1.0F + result.influence_uv_radius;
    result.visibility = depth_visible && overlaps_viewport ? 1.0F : 0.0F;
    return result;
}

} // namespace lg::spacetime
