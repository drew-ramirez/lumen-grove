#include "passes/DenoisePass.hpp"

#include <array>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

TEST_CASE("Denoise guide plan keeps raw output and requires guide buffers",
          "[render][denoise]")
{
    const lg::passes::DenoiseSettings settings{
        .enabled = true,
        .keep_raw_output = true,
        .iterations = 0U,
        .radius = 0U,
    };

    const auto plan = lg::passes::plan_denoise_guides(settings, true, true);
    REQUIRE(plan.should_denoise);
    REQUIRE(plan.settings.iterations == 1U);
    REQUIRE(plan.settings.radius == 1U);

    auto destructive = settings;
    destructive.keep_raw_output = false;
    const auto destructive_plan =
        lg::passes::plan_denoise_guides(destructive, true, true);
    REQUIRE_FALSE(destructive_plan.should_denoise);
    REQUIRE(destructive_plan.skip_reason.find("raw output") !=
            std::string::npos);
}

TEST_CASE("Denoise guide edge weight rejects object discontinuities",
          "[render][denoise]")
{
    const lg::passes::DenoiseSettings settings{
        .enabled = true,
    };
    const lg::passes::DenoiseGuidePixel center{
        .object_id = 7U,
    };
    auto neighbor = center;
    neighbor.object_id = 8U;

    REQUIRE(lg::passes::denoise_guide_edge_weight(center, neighbor, settings) ==
            Catch::Approx(0.0F));

    neighbor.object_id = 7U;
    neighbor.depth = center.depth + 0.01F;
    REQUIRE(lg::passes::denoise_guide_edge_weight(center, neighbor, settings) >
            0.0F);
}

TEST_CASE("Spatial denoise weighted average ignores negative weights",
          "[render][denoise]")
{
    const std::array colors{
        glm::vec3{1.0F, 0.0F, 0.0F},
        glm::vec3{0.0F, 1.0F, 0.0F},
        glm::vec3{0.0F, 0.0F, 1.0F},
    };
    const std::array weights{1.0F, -4.0F, 3.0F};

    const auto denoised =
        lg::passes::spatial_denoise_weighted_average(colors, weights);
    REQUIRE(denoised.x == Catch::Approx(0.25F));
    REQUIRE(denoised.y == Catch::Approx(0.0F));
    REQUIRE(denoised.z == Catch::Approx(0.75F));
}

TEST_CASE("Spatial denoise comparison reports visible luminance changes",
          "[render][denoise]")
{
    const auto stable = lg::passes::compare_spatial_denoise_result(
        glm::vec3{0.2F, 0.2F, 0.2F}, glm::vec3{0.205F, 0.205F, 0.205F});
    REQUIRE_FALSE(stable.visibly_changed);

    const auto changed = lg::passes::compare_spatial_denoise_result(
        glm::vec3{0.2F, 0.2F, 0.2F}, glm::vec3{0.3F, 0.3F, 0.3F});
    REQUIRE(changed.visibly_changed);
    REQUIRE(changed.luminance_delta > 0.09F);
}
