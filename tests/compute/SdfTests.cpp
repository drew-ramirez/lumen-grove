#include "compute/Sdf.hpp"
#include "vk/ShaderInterface.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <filesystem>

TEST_CASE("SDF raymarch settings clamp debug-safe bounds", "[compute][sdf]")
{
    const auto settings = lg::compute::clamp_sdf_raymarch_settings(
        lg::compute::SdfRaymarchSettings{
            .max_steps = 0U,
            .epsilon = 0.0F,
            .max_distance = 0.0F,
            .normal_epsilon = 0.0F,
        });

    REQUIRE(settings.max_steps == 1U);
    REQUIRE(settings.epsilon == Catch::Approx(0.00001F));
    REQUIRE(settings.max_distance == Catch::Approx(0.1F));
    REQUIRE(settings.normal_epsilon == Catch::Approx(settings.epsilon));
}

TEST_CASE("SDF primitives return signed distances", "[compute][sdf][sdf-math]")
{
    REQUIRE(lg::compute::sdf_sphere({0.0F, 0.0F, 0.0F},
                                    {0.0F, 0.0F, 0.0F},
                                    1.0F) == Catch::Approx(-1.0F));
    REQUIRE(lg::compute::sdf_sphere({2.0F, 0.0F, 0.0F},
                                    {0.0F, 0.0F, 0.0F},
                                    1.0F) == Catch::Approx(1.0F));
    REQUIRE(lg::compute::sdf_box({0.0F, 0.0F, 0.0F},
                                 {0.0F, 0.0F, 0.0F},
                                 {1.0F, 1.0F, 1.0F}) == Catch::Approx(-1.0F));
}

TEST_CASE("SDF smooth union stays below either source near blend",
          "[compute][sdf][sdf-math]")
{
    const float combined = lg::compute::sdf_smooth_union(0.1F, 0.1F, 0.5F);

    REQUIRE(combined < 0.1F);
}

TEST_CASE("SDF raymarch reference reports hit and miss",
          "[compute][sdf][sdf-math]")
{
    const lg::compute::SdfRaymarchSettings settings{
        .max_steps = 64U,
        .epsilon = 0.001F,
        .max_distance = 16.0F,
    };

    const auto hit = lg::compute::raymarch_sphere_reference(
        lg::compute::SdfRay{.origin = {0.0F, 0.0F, 4.0F},
                            .direction = {0.0F, 0.0F, -1.0F}},
        {0.0F, 0.0F, 0.0F},
        1.0F,
        settings);
    const auto miss = lg::compute::raymarch_sphere_reference(
        lg::compute::SdfRay{.origin = {0.0F, 4.0F, 4.0F},
                            .direction = {0.0F, 0.0F, -1.0F}},
        {0.0F, 0.0F, 0.0F},
        1.0F,
        settings);

    REQUIRE(hit.hit);
    REQUIRE(hit.distance == Catch::Approx(3.0F).margin(0.01F));
    REQUIRE_FALSE(miss.hit);
}

TEST_CASE("SDF preview stats size fullscreen dispatch",
          "[compute][sdf][sdf-preview]")
{
    const auto stats = lg::compute::make_sdf_preview_stats(
        VkExtent2D{1920U, 1080U},
        lg::compute::SdfRaymarchSettings{.max_steps = 128U, .epsilon = 0.002F});

    REQUIRE(stats.extent.width == 1920U);
    REQUIRE(stats.extent.height == 1080U);
    REQUIRE(stats.groups.x == 120U);
    REQUIRE(stats.groups.y == 68U);
    REQUIRE(stats.max_steps == 128U);
    REQUIRE(stats.epsilon == Catch::Approx(0.002F));
}

TEST_CASE("SDF preview shader matches storage image interface",
          "[compute][sdf][sdf-preview][shader-interface]")
{
    const auto shader_root = std::filesystem::path{LG_SOURCE_DIR} / "shaders";
    const std::array sources{shader_root / "compute/sdf_preview.comp"};
    const auto diagnostics = lg::vk::validate_shader_sources(
        lg::vk::make_sdf_preview_shader_spec(), sources, shader_root);

    REQUIRE(diagnostics.empty());
}
