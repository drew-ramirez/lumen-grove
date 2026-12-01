#include "tools/GpuProfiler.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <limits>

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

TEST_CASE("GPU timestamps use the device period and queue bit width",
          "[render][profiler]")
{
    using lg::tools::gpu_timestamp_delta_ms;
    constexpr std::uint64_t max_36_bit = (std::uint64_t{1} << 36U) - 1U;
    constexpr auto max_64_bit = std::numeric_limits<std::uint64_t>::max();

    REQUIRE(gpu_timestamp_delta_ms(10, 250'010, 36, 4.0F) ==
            Catch::Approx(1.0));
    REQUIRE(gpu_timestamp_delta_ms(max_36_bit - 2, 5, 36, 4.0F) ==
            Catch::Approx(0.000032));
    REQUIRE(gpu_timestamp_delta_ms(max_64_bit - 2, 5, 64, 4.0F) ==
            Catch::Approx(0.000032));
    REQUIRE(gpu_timestamp_delta_ms(10, 250'010, 0, 4.0F) == 0.0);
}
