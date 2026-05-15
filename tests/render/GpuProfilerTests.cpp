#include "tools/GpuProfiler.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>

TEST_CASE("GPU profiler sums delayed pass timings", "[render][profiler]")
{
    const std::array passes{
        lg::tools::GpuPassTiming{.name = "shadow", .gpu_time_ms = 0.25},
        lg::tools::GpuPassTiming{.name = "mesh", .gpu_time_ms = 1.50},
        lg::tools::GpuPassTiming{.name = "bad readback", .gpu_time_ms = -2.0},
    };

    REQUIRE(lg::tools::sum_gpu_pass_time_ms(passes) ==
            Catch::Approx(1.75).margin(0.0001));
}

TEST_CASE("GPU frame profile preserves CPU and per-pass timings",
          "[render][profiler]")
{
    const std::array passes{
        lg::tools::GpuPassTiming{.name = "tone map", .gpu_time_ms = 0.3},
    };

    const auto profile = lg::tools::make_gpu_frame_profile(16.6, passes);

    REQUIRE(profile.cpu_frame_time_ms == Catch::Approx(16.6));
    REQUIRE(profile.gpu_frame_time_ms == Catch::Approx(0.3));
    REQUIRE(profile.passes.size() == 1);
    REQUIRE(profile.passes.front().name == "tone map");
}
