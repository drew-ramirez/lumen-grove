#include "passes/DenoisePass.hpp"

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
