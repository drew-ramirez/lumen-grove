#include "core/Math.hpp"
#include "spacetime/Spacetime.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <glm/geometric.hpp>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>

namespace {

[[nodiscard]] std::string read_text_file(const std::filesystem::path& path)
{
    std::ifstream input{path, std::ios::binary};
    return {std::istreambuf_iterator<char>{input},
            std::istreambuf_iterator<char>{}};
}

[[nodiscard]] std::size_t count_occurrences(std::string_view text,
                                            std::string_view needle) noexcept
{
    std::size_t count{0U};
    std::size_t offset{0U};
    while ((offset = text.find(needle, offset)) != std::string_view::npos) {
        ++count;
        offset += needle.size();
    }
    return count;
}

[[nodiscard]] std::string_view
black_hole_shader_body(std::string_view shader) noexcept
{
    constexpr std::string_view start_marker{
        "BlackHoleSample renderWorldSpaceBlackHoleSample"};
    constexpr std::string_view end_marker{"float localizedLensInfluence"};
    const auto start = shader.find(start_marker);
    const auto end = shader.find(end_marker, start);
    if (start == std::string_view::npos || end == std::string_view::npos) {
        return {};
    }
    return shader.substr(start, end - start);
}

} // namespace

TEST_CASE("Spacetime demo mode parses public CLI values", "[spacetime]")
{
    REQUIRE(lg::spacetime::parse_spacetime_demo_mode("none") ==
            lg::spacetime::SpacetimeDemoMode::none);
    REQUIRE(lg::spacetime::parse_spacetime_demo_mode("lensing") ==
            lg::spacetime::SpacetimeDemoMode::lensing);
    REQUIRE(lg::spacetime::parse_spacetime_demo_mode("blackhole") ==
            lg::spacetime::SpacetimeDemoMode::blackhole);
    REQUIRE(lg::spacetime::parse_spacetime_demo_mode("nbody") ==
            lg::spacetime::SpacetimeDemoMode::nbody);
    REQUIRE(lg::spacetime::parse_spacetime_demo_mode("neutron-star") ==
            lg::spacetime::SpacetimeDemoMode::neutron_star);
    REQUIRE_THROWS_AS(lg::spacetime::parse_spacetime_demo_mode("showcase"),
                      std::invalid_argument);
}

TEST_CASE("Spacetime settings clamp risky ranges", "[spacetime]")
{
    const auto settings = lg::spacetime::clamp_spacetime_settings(
        lg::spacetime::SpacetimeSettings{
            .mass = -1.0F,
            .radius = 0.0F,
            .disk_inner_radius = 9.0F,
            .disk_outer_radius = 1.0F,
            .disk_radial_inflow_speed = -1.0F,
            .disk_turbulence_evolution_speed = 3.0F,
            .fov_degrees = 5.0F,
            .disk_inclination = 4.0F,
            .ring_brightness = -1.0F,
            .starfield_brightness = 8.0F,
            .lensing_strength = -1.0F,
            .camera_distance = 0.5F,
            .observer_velocity = 2.0F,
            .kerr_spin = -2.0F,
        });

    REQUIRE(settings.mass > 0.0F);
    REQUIRE(settings.radius > 0.0F);
    REQUIRE(settings.disk_outer_radius > settings.disk_inner_radius);
    REQUIRE(settings.disk_radial_inflow_speed >= 0.0F);
    REQUIRE(settings.disk_turbulence_evolution_speed <= 1.0F);
    REQUIRE(settings.fov_degrees >= 20.0F);
    REQUIRE(settings.disk_inclination <= 1.25F);
    REQUIRE(settings.ring_brightness >= 0.0F);
    REQUIRE(settings.starfield_brightness <= 4.0F);
    REQUIRE(settings.lensing_strength >= 0.0F);
    REQUIRE(settings.camera_distance >= 2.0F);
    REQUIRE(settings.observer_velocity <= 0.95F);
    REQUIRE(settings.kerr_spin >= -0.99F);
}

TEST_CASE("Spacetime black hole preset loads flowing data-driven disk defaults",
          "[spacetime]")
{
    const auto preset = lg::spacetime::load_spacetime_black_hole_preset(
        std::filesystem::path{LG_SOURCE_DIR} /
        "data/renderer_presets/spacetime_blackhole.json");
    const auto& settings = preset.settings;

    REQUIRE(settings.mode == lg::spacetime::SpacetimeDemoMode::blackhole);
    REQUIRE(settings.disk_inner_radius == Catch::Approx(3.0F));
    REQUIRE(settings.disk_outer_radius == Catch::Approx(10.5F));
    REQUIRE(settings.disk_density == Catch::Approx(1.35F));
    REQUIRE(settings.disk_scale_height == Catch::Approx(0.42F));
    REQUIRE(settings.disk_extinction == Catch::Approx(2.6F));
    REQUIRE(settings.disk_turbulence == Catch::Approx(1.05F));
    REQUIRE(settings.disk_flow_speed == Catch::Approx(1.0F));
    REQUIRE(settings.disk_radial_inflow_speed == Catch::Approx(0.006F));
    REQUIRE(settings.disk_turbulence_evolution_speed == Catch::Approx(0.02F));
    REQUIRE(preset.quality == lg::spacetime::SpacetimeQualityMode::balanced);
    REQUIRE(preset.inner_color.r > preset.inner_color.b);
    REQUIRE(preset.outer_color.r > preset.outer_color.b);
    REQUIRE(preset.exposure == Catch::Approx(1.0F));
    REQUIRE(preset.bloom_intensity == Catch::Approx(0.22F));
    const float observer_rs =
        glm::length(preset.camera_position - preset.black_hole_position) /
        preset.black_hole_world_radius;
    REQUIRE(observer_rs > settings.disk_outer_radius + 2.0F);
}

TEST_CASE("Spacetime quality profiles clamp integration budgets",
          "[spacetime][quality]")
{
    const auto low = lg::spacetime::spacetime_quality_profile(
        lg::spacetime::SpacetimeQualityMode::low);
    const auto balanced = lg::spacetime::spacetime_quality_profile(
        lg::spacetime::SpacetimeQualityMode::balanced);
    const auto high = lg::spacetime::spacetime_quality_profile(
        lg::spacetime::SpacetimeQualityMode::high);

    REQUIRE(low.max_steps == 256U);
    REQUIRE(low.min_delta_phi == Catch::Approx(0.012F));
    REQUIRE(low.max_delta_phi == Catch::Approx(0.040F));
    REQUIRE(balanced.max_steps == 512U);
    REQUIRE(balanced.min_delta_phi == Catch::Approx(0.006F));
    REQUIRE(balanced.max_delta_phi == Catch::Approx(0.025F));
    REQUIRE(high.max_steps == 1024U);
    REQUIRE(high.min_delta_phi == Catch::Approx(0.003F));
    REQUIRE(high.max_delta_phi == Catch::Approx(0.015F));
}

TEST_CASE("Malformed spacetime black hole preset reports startup error",
          "[spacetime][preset]")
{
    const auto path = std::filesystem::temp_directory_path() /
                      "lumen_grove_bad_spacetime_showcase.json";
    {
        std::ofstream output{path};
        output << R"({"version": 2, "spacetime": {"quality": "balanced"}})";
    }

    REQUIRE_THROWS_WITH(
        lg::spacetime::load_spacetime_black_hole_preset(path),
        Catch::Matchers::ContainsSubstring("spacetime black hole preset"));
    std::filesystem::remove(path);
}

TEST_CASE("Spacetime showcase integrates explicit disk plane crossings",
          "[spacetime][shader][disk]")
{
    const auto shader = read_text_file(std::filesystem::path{LG_SOURCE_DIR} /
                                       "shaders/spacetime/showcase.comp");

    REQUIRE(count_occurrences(shader, "accumulateDiskPlaneCrossing(") >= 2U);
}

TEST_CASE("Spacetime showcase does not classify exhausted rays as escaped",
          "[spacetime][shader][geodesic]")
{
    const auto shader = read_text_file(std::filesystem::path{LG_SOURCE_DIR} /
                                       "shaders/spacetime/showcase.comp");

    REQUIRE(count_occurrences(black_hole_shader_body(shader), "unresolved") >=
            2U);
}

TEST_CASE("Spacetime showcase photon ring comes from ray transport",
          "[spacetime][shader][geodesic]")
{
    const auto shader = read_text_file(std::filesystem::path{LG_SOURCE_DIR} /
                                       "shaders/spacetime/showcase.comp");

    REQUIRE(black_hole_shader_body(shader).find("photonRing") ==
            std::string_view::npos);
    REQUIRE(black_hole_shader_body(shader).find("gaussian") ==
            std::string_view::npos);
}

TEST_CASE("Spacetime showcase uses normalized Schwarzschild RK4 orbit",
          "[spacetime][shader][geodesic]")
{
    const auto shader = read_text_file(std::filesystem::path{LG_SOURCE_DIR} /
                                       "shaders/spacetime/showcase.comp");

    REQUIRE(count_occurrences(shader, "rk4OrbitStep(") >= 2U);
    REQUIRE(shader.find("1.5 * state.x * state.x - state.x") !=
            std::string_view::npos);
    REQUIRE(count_occurrences(shader, "trajectoryBlend") >= 2U);
}

TEST_CASE("Black hole critical rays receive a bounded continuation budget",
          "[spacetime][shader][geodesic][critical]")
{
    const auto shader = read_text_file(std::filesystem::path{LG_SOURCE_DIR} /
                                       "shaders/spacetime/showcase.comp");

    REQUIRE(shader.find("photonOrbitWeight") != std::string_view::npos);
    REQUIRE(shader.find("criticalStepBudget") != std::string_view::npos);
    REQUIRE(shader.find("maximumOrbitSteps = 2048") != std::string_view::npos);
    REQUIRE(shader.find("requestedSteps * 2") != std::string_view::npos);
}

TEST_CASE("Spacetime showcase samples turbulent disk volume",
          "[spacetime][shader][disk]")
{
    const auto shader = read_text_file(std::filesystem::path{LG_SOURCE_DIR} /
                                       "shaders/spacetime/showcase.comp");

    REQUIRE(count_occurrences(shader, "diskVolumeDensity(") >= 2U);
    REQUIRE(count_occurrences(shader, "sampleDiskNoiseAtlas(") >= 2U);
    REQUIRE(count_occurrences(shader, "accumulateDiskSegment(") >= 2U);
}

TEST_CASE("Spacetime showcase disk noise is periodic across the azimuth seam",
          "[spacetime][shader][disk]")
{
    const auto shader = read_text_file(std::filesystem::path{LG_SOURCE_DIR} /
                                       "shaders/spacetime/showcase.comp");

    REQUIRE(count_occurrences(shader, "periodicAtlasCoordinates(") >= 2U);
}

TEST_CASE(
    "Black hole disk flow advects in the disk plane without vertical scrolling",
    "[spacetime][shader][disk]")
{
    const auto shader = read_text_file(std::filesystem::path{LG_SOURCE_DIR} /
                                       "shaders/spacetime/showcase.comp");

    REQUIRE(shader.find("flowSpeed * 0.16") != std::string_view::npos);
    REQUIRE(shader.find("radialInflow") != std::string_view::npos);
    REQUIRE(shader.find("turbulenceEvolution") != std::string_view::npos);
    REQUIRE(shader.find("warpedHeight") != std::string_view::npos);
    REQUIRE(shader.find("spiralPitch") != std::string_view::npos);
    REQUIRE(shader.find("height * 0.31 + time") == std::string_view::npos);
    REQUIRE(shader.find("flowSpeed * 0.08") == std::string_view::npos);
}

TEST_CASE("Black hole transport clips terminal segments and rejects partial "
          "unresolved beauty",
          "[spacetime][shader][geodesic]")
{
    const auto shader = read_text_file(std::filesystem::path{LG_SOURCE_DIR} /
                                       "shaders/spacetime/showcase.comp");
    const auto body = black_hole_shader_body(shader);

    REQUIRE(shader.find("clipOrbitStateToBoundary") != std::string_view::npos);
    REQUIRE(shader.find("diskCrossings") != std::string_view::npos);
    REQUIRE(shader.find("totalPhi") != std::string_view::npos);
    REQUIRE(shader.find("radialCaptureImpact") != std::string_view::npos);
    REQUIRE(body.find("resolvedSampleCount") != std::string_view::npos);
    REQUIRE(body.find("partial unresolved radiance") == std::string_view::npos);
}

TEST_CASE("Lensing mode forms Einstein arcs from an animated source",
          "[spacetime][shader][lensing]")
{
    const auto shader = read_text_file(std::filesystem::path{LG_SOURCE_DIR} /
                                       "shaders/spacetime/showcase.comp");

    REQUIRE(shader.find("lensGalaxy(") != std::string_view::npos);
    REQUIRE(shader.find("einsteinRadius * einsteinRadius") !=
            std::string_view::npos);
    REQUIRE(shader.find("animatedSource") != std::string_view::npos);
}

TEST_CASE("N-body mode consumes uploaded simulation positions and trails",
          "[spacetime][shader][nbody]")
{
    const auto shader = read_text_file(std::filesystem::path{LG_SOURCE_DIR} /
                                       "shaders/spacetime/showcase.comp");

    REQUIRE(count_occurrences(shader, "nbodyBodies") >= 2U);
    REQUIRE(count_occurrences(shader, "nbodyTrails") >= 2U);
    REQUIRE(shader.find("time * (0.16 + float(body)") ==
            std::string_view::npos);
}

TEST_CASE("Neutron-star mode traces a material surface and rotating hotspots",
          "[spacetime][shader][neutron-star]")
{
    const auto shader = read_text_file(std::filesystem::path{LG_SOURCE_DIR} /
                                       "shaders/spacetime/showcase.comp");

    REQUIRE(count_occurrences(shader, "traceNeutronSurface(") >= 2U);
    REQUIRE(shader.find("surfaceHit") != std::string_view::npos);
    REQUIRE(shader.find("neutronMagneticAxis") != std::string_view::npos);
    REQUIRE(shader.find("neutronMagnetosphere") != std::string_view::npos);
    REQUIRE(shader.find("smoothstep(0.12, 0.135") == std::string_view::npos);
}

TEST_CASE("Spacetime showcase has no screen-space compositing boundary",
          "[spacetime][shader][world-space]")
{
    const auto shader = read_text_file(std::filesystem::path{LG_SOURCE_DIR} /
                                       "shaders/spacetime/showcase.comp");
    const auto body = black_hole_shader_body(shader);

    REQUIRE(body.find("reconstructWorldRay(") != std::string_view::npos);
    REQUIRE(body.find("lensInfluence") == std::string_view::npos);
    REQUIRE(body.find("12.5") == std::string_view::npos);
    REQUIRE(body.find("sourceSceneColor") == std::string_view::npos);
}

TEST_CASE("Spacetime lens projection keeps black hole object local",
          "[spacetime][projection]")
{
    const auto view = lg::math::look_at_rh(
        {0.0F, 0.0F, 3.0F}, {0.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F});
    const auto projection = lg::math::vulkan_reversed_perspective_rh(
        1.0471975512F, 16.0F / 9.0F, 0.1F, 100.0F);
    const auto view_projection = projection * view;

    const auto lens = lg::spacetime::project_spacetime_lens_object(
        lg::spacetime::SpacetimeSettings{},
        {0.0F, 0.0F, -3.75F},
        0.42F,
        view,
        projection,
        view_projection);

    REQUIRE(lens.visibility == Catch::Approx(1.0F));
    REQUIRE(lens.center_uv.x == Catch::Approx(0.5F).margin(0.001F));
    REQUIRE(lens.center_uv.y == Catch::Approx(0.5F).margin(0.001F));
    REQUIRE(lens.horizon_uv_radius > 0.02F);
    REQUIRE(lens.horizon_uv_radius < 0.12F);
    REQUIRE(lens.influence_uv_radius > lens.horizon_uv_radius);
    REQUIRE(lens.influence_uv_radius < 0.55F);
}

TEST_CASE("Spacetime lens projection keeps renderer screen-space Y",
          "[spacetime][projection]")
{
    const auto view = lg::math::look_at_rh(
        {0.0F, 0.0F, 3.0F}, {0.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F});
    const auto projection = lg::math::vulkan_reversed_perspective_rh(
        1.0471975512F, 16.0F / 9.0F, 0.1F, 100.0F);
    const auto view_projection = projection * view;

    const auto lens = lg::spacetime::project_spacetime_lens_object(
        lg::spacetime::SpacetimeSettings{},
        {0.0F, 1.0F, -3.75F},
        0.42F,
        view,
        projection,
        view_projection);

    REQUIRE(lens.visibility == Catch::Approx(1.0F));
    REQUIRE(lens.center_uv.y < 0.5F);
}
TEST_CASE("Spacetime lens projection keeps showcase lens compact",
          "[spacetime][projection]")
{
    const auto view = lg::math::look_at_rh(
        {0.0F, 0.0F, 3.0F}, {0.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F});
    const auto projection = lg::math::vulkan_reversed_perspective_rh(
        1.0471975512F, 16.0F / 9.0F, 0.1F, 100.0F);
    const auto view_projection = projection * view;

    const auto lens = lg::spacetime::project_spacetime_lens_object(
        lg::spacetime::SpacetimeSettings{
            .mode = lg::spacetime::SpacetimeDemoMode::blackhole,
            .disk_outer_radius = 32.0F,
        },
        {0.0F, 0.0F, -3.75F},
        0.42F,
        view,
        projection,
        view_projection);

    REQUIRE(lens.visibility == Catch::Approx(1.0F));
    REQUIRE(lens.influence_uv_radius > lens.horizon_uv_radius * 4.5F);
    REQUIRE(lens.influence_uv_radius < 0.65F);
}

TEST_CASE("Spacetime lens projection handles close showcase camera distances",
          "[spacetime][projection]")
{
    const auto view = lg::math::look_at_rh(
        {0.0F, 0.0F, -2.9F}, {0.0F, 0.0F, -3.75F}, {0.0F, 1.0F, 0.0F});
    const auto projection = lg::math::vulkan_reversed_perspective_rh(
        1.0471975512F, 16.0F / 9.0F, 0.1F, 100.0F);
    const auto view_projection = projection * view;

    const auto lens = lg::spacetime::project_spacetime_lens_object(
        lg::spacetime::SpacetimeSettings{
            .mode = lg::spacetime::SpacetimeDemoMode::blackhole,
        },
        {0.0F, 0.0F, -3.75F},
        0.42F,
        view,
        projection,
        view_projection);

    REQUIRE(lens.visibility == Catch::Approx(1.0F));
    REQUIRE(lens.horizon_uv_radius == Catch::Approx(0.18F));
    REQUIRE(lens.influence_uv_radius >= lens.horizon_uv_radius * 2.6F);
    REQUIRE(lens.influence_uv_radius < 0.76F);
}
TEST_CASE("Spacetime lens projection hides objects behind the camera",
          "[spacetime][projection]")
{
    const auto view = lg::math::look_at_rh(
        {0.0F, 0.0F, 3.0F}, {0.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F});
    const auto projection = lg::math::vulkan_reversed_perspective_rh(
        1.0471975512F, 16.0F / 9.0F, 0.1F, 100.0F);

    const auto lens = lg::spacetime::project_spacetime_lens_object(
        lg::spacetime::SpacetimeSettings{},
        {0.0F, 0.0F, 5.0F},
        0.42F,
        view,
        projection,
        projection * view);

    REQUIRE(lens.visibility == Catch::Approx(0.0F));
}

TEST_CASE("Spacetime lens projection responds to camera translation",
          "[spacetime][projection]")
{
    const auto view = lg::math::look_at_rh(
        {1.5F, 0.0F, 3.0F}, {1.5F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F});
    const auto projection = lg::math::vulkan_reversed_perspective_rh(
        1.0471975512F, 16.0F / 9.0F, 0.1F, 100.0F);

    const auto lens = lg::spacetime::project_spacetime_lens_object(
        lg::spacetime::SpacetimeSettings{},
        {0.0F, 0.0F, -3.75F},
        0.42F,
        view,
        projection,
        projection * view);

    REQUIRE(lens.visibility == Catch::Approx(1.0F));
    REQUIRE(lens.center_uv.x < 0.5F);
}
