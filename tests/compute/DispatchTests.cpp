#include "compute/Dispatch.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Compute dispatch sizing covers partial workgroups",
          "[compute][dispatch]")
{
    const auto groups = lg::compute::make_dispatch_groups(
        lg::compute::DispatchExtent{.x = 1920U, .y = 1080U, .z = 1U},
        lg::compute::WorkgroupSize{.x = 16U, .y = 16U, .z = 1U});

    REQUIRE(groups.x == 120U);
    REQUIRE(groups.y == 68U);
    REQUIRE(groups.z == 1U);
}

TEST_CASE("Compute dispatch sizing supports 3D workloads",
          "[compute][dispatch]")
{
    const auto groups = lg::compute::make_dispatch_groups(
        lg::compute::DispatchExtent{.x = 1025U, .y = 7U, .z = 65U},
        lg::compute::WorkgroupSize{.x = 64U, .y = 4U, .z = 32U});

    REQUIRE(groups.x == 17U);
    REQUIRE(groups.y == 2U);
    REQUIRE(groups.z == 3U);
}

TEST_CASE("Compute dispatch sizing clamps zero extent and local sizes",
          "[compute][dispatch]")
{
    const auto groups = lg::compute::make_dispatch_groups(
        lg::compute::DispatchExtent{.x = 0U, .y = 0U, .z = 0U},
        lg::compute::WorkgroupSize{.x = 0U, .y = 0U, .z = 0U});

    REQUIRE(groups.x == 1U);
    REQUIRE(groups.y == 1U);
    REQUIRE(groups.z == 1U);
}
