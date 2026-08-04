#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace lg::spacetime {

enum class SpacetimeDemoMode {
    none,
    lensing,
    blackhole,
    nbody,
    neutron_star,
};

enum class SpacetimeDebugMode {
    beauty,
    escape,
    horizon_hit,
    step_count,
    disk_hit_mask,
    field_grid,
    integrator_branch,
    orbit_error,
    disk_image_order,
    unresolved_samples,
    orbital_velocity,
    neutron_density,
    neutron_pressure,
    neutron_mass_profile,
};

enum class SpacetimeQualityMode : std::uint32_t {
    low,
    balanced,
    high,
};

struct SpacetimeQualityProfile {
    std::uint32_t max_steps{512U};
    float min_delta_phi{0.006F};
    float max_delta_phi{0.025F};
};

struct SpacetimeSettings {
    SpacetimeDemoMode mode{SpacetimeDemoMode::none};
    SpacetimeDebugMode debug_mode{SpacetimeDebugMode::beauty};
    SpacetimeQualityMode quality_mode{SpacetimeQualityMode::balanced};
    float mass{1.0F};
    float radius{1.0F};
    float disk_inner_radius{2.2F};
    float disk_outer_radius{8.0F};
    float disk_brightness{4.8F};
    float disk_density{1.0F};
    float disk_scale_height{0.25F};
    float disk_extinction{1.0F};
    float disk_turbulence{0.75F};
    float disk_flow_speed{1.0F};
    float disk_radial_inflow_speed{0.006F};
    float disk_turbulence_evolution_speed{0.02F};
    float fov_degrees{54.0F};
    float disk_inclination{0.58F};
    float ring_brightness{3.8F};
    float starfield_brightness{1.25F};
    float lensing_strength{1.25F};
    float lensing_einstein_radius{0.24F};
    float lensing_external_shear{0.08F};
    float lensing_source_speed{1.0F};
    float camera_distance{4.8F};
    float observer_velocity{0.0F};
    float kerr_spin{0.0F};
    float neutron_mass_solar{1.4F};
    float neutron_radius_km{12.0F};
    float neutron_rotation_hz{1.0F};
    float neutron_magnetic_obliquity{0.61F};
    float neutron_hotspot_angle{0.21F};
    float neutron_field_brightness{0.7F};
    float neutron_beam_brightness{1.2F};
    bool use_geodesic_lut{true};
    bool redshift_enabled{true};
    bool doppler_enabled{true};
};

struct SpacetimeBlackHolePreset {
    SpacetimeSettings settings{};
    SpacetimeQualityMode quality{SpacetimeQualityMode::balanced};
    glm::vec3 camera_position{0.0F, 0.0F, 3.0F};
    glm::vec3 black_hole_position{0.0F, 0.0F, -5.2F};
    float black_hole_world_radius{0.5F};
    glm::vec3 disk_normal{0.0F, 0.984F, 0.179F};
    glm::vec3 inner_color{0.72F, 0.88F, 1.0F};
    glm::vec3 middle_color{0.58F, 0.76F, 1.0F};
    glm::vec3 outer_color{0.95F, 0.52F, 0.22F};
    glm::vec3 sky_tint{0.32F, 0.42F, 0.62F};
    float exposure{1.0F};
    float bloom_intensity{0.32F};
};

struct SpacetimeLensProjection {
    glm::vec2 center_uv{0.5F, 0.5F};
    float horizon_uv_radius{0.055F};
    float influence_uv_radius{0.34F};
    float visibility{0.0F};
    float view_distance{4.8F};
    float object_radius{0.42F};
    glm::vec3 disk_normal{0.0F, 0.84F, 0.54F};
    bool source_scene_enabled{false};
};

[[nodiscard]] SpacetimeDemoMode
parse_spacetime_demo_mode(std::string_view text);
[[nodiscard]] std::string_view
spacetime_demo_mode_name(SpacetimeDemoMode mode) noexcept;
[[nodiscard]] std::string_view
spacetime_debug_mode_name(SpacetimeDebugMode mode) noexcept;
[[nodiscard]] SpacetimeQualityProfile
spacetime_quality_profile(SpacetimeQualityMode mode) noexcept;
[[nodiscard]] std::filesystem::path spacetime_black_hole_preset_path();
[[nodiscard]] SpacetimeBlackHolePreset
load_spacetime_black_hole_preset(const std::filesystem::path& path);
[[nodiscard]] SpacetimeSettings
make_spacetime_demo_settings(SpacetimeDemoMode mode);
[[nodiscard]] SpacetimeSettings
clamp_spacetime_settings(SpacetimeSettings settings) noexcept;
[[nodiscard]] bool is_spacetime_enabled(SpacetimeDemoMode mode) noexcept;
[[nodiscard]] SpacetimeLensProjection
project_spacetime_lens_object(const SpacetimeSettings& settings,
                              glm::vec3 world_position,
                              float world_horizon_radius,
                              const glm::mat4& view,
                              const glm::mat4& projection,
                              const glm::mat4& view_projection) noexcept;

} // namespace lg::spacetime
