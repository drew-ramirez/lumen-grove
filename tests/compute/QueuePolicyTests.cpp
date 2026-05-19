#include "compute/QueuePolicy.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>

TEST_CASE("Compute queue policy chooses dedicated compute when available",
          "[compute][queue-policy]")
{
    const std::array families{
        lg::compute::QueueFamilySupport{
            .family_index = 0U,
            .queue_count = 1U,
            .graphics = true,
            .compute = true,
            .present = true,
        },
        lg::compute::QueueFamilySupport{
            .family_index = 1U,
            .queue_count = 1U,
            .compute = true,
        },
    };

    const auto policy = lg::compute::choose_compute_queue_policy(families);
    const auto stats = lg::compute::make_compute_queue_stats(policy);

    REQUIRE(policy.mode ==
            lg::compute::ComputeQueueMode::dedicated_compute_available);
    REQUIRE(policy.graphics_family == 0U);
    REQUIRE(policy.compute_family == 1U);
    REQUIRE(policy.async_supported);
    REQUIRE_FALSE(policy.single_queue_baseline);
    REQUIRE(stats.dedicated_compute_available);
    REQUIRE_FALSE(stats.graphics_compute_shared);
}

TEST_CASE("Compute queue policy falls back to graphics shared baseline",
          "[compute][queue-policy]")
{
    const std::array families{
        lg::compute::QueueFamilySupport{
            .family_index = 3U,
            .queue_count = 1U,
            .graphics = true,
            .compute = true,
            .present = true,
        },
    };

    const auto policy = lg::compute::choose_compute_queue_policy(families);
    const auto stats = lg::compute::make_compute_queue_stats(policy);

    REQUIRE(policy.mode == lg::compute::ComputeQueueMode::graphics_shared);
    REQUIRE(policy.graphics_family == 3U);
    REQUIRE(policy.compute_family == 3U);
    REQUIRE_FALSE(policy.async_supported);
    REQUIRE(policy.single_queue_baseline);
    REQUIRE(stats.graphics_compute_shared);
    REQUIRE(stats.single_queue_baseline);
}

TEST_CASE("Compute queue policy reports unavailable without compute support",
          "[compute][queue-policy]")
{
    const std::array families{
        lg::compute::QueueFamilySupport{
            .family_index = 0U,
            .queue_count = 1U,
            .graphics = true,
            .present = true,
        },
    };

    const auto policy = lg::compute::choose_compute_queue_policy(families);

    REQUIRE(policy.mode ==
            lg::compute::ComputeQueueMode::dedicated_compute_unavailable);
    REQUIRE(policy.compute_family == lg::compute::invalid_queue_family);
    REQUIRE_FALSE(policy.async_supported);
}

TEST_CASE("Async compute decision stays disabled by default",
          "[compute][queue-policy][async-compute]")
{
    const lg::compute::ComputeQueuePolicy policy{
        .mode = lg::compute::ComputeQueueMode::dedicated_compute_available,
        .graphics_family = 0U,
        .compute_family = 1U,
        .async_supported = true,
        .single_queue_baseline = false,
    };

    const auto decision =
        lg::compute::choose_async_compute_decision(policy, {});

    REQUIRE_FALSE(decision.enabled);
    REQUIRE(decision.fallback_to_single_queue);
    REQUIRE(decision.sync_plan ==
            lg::compute::AsyncComputeSyncPlan::single_queue_ordering);
}

TEST_CASE("Async compute decision enables only with dedicated queue request",
          "[compute][queue-policy][async-compute]")
{
    const lg::compute::ComputeQueuePolicy policy{
        .mode = lg::compute::ComputeQueueMode::dedicated_compute_available,
        .graphics_family = 0U,
        .compute_family = 1U,
        .async_supported = true,
        .single_queue_baseline = false,
    };

    const auto decision = lg::compute::choose_async_compute_decision(
        policy, lg::compute::AsyncComputeSettings{.requested = true});

    REQUIRE(decision.enabled);
    REQUIRE_FALSE(decision.fallback_to_single_queue);
    REQUIRE(decision.sync_plan ==
            lg::compute::AsyncComputeSyncPlan::timeline_semaphore_handoff);
    REQUIRE(decision.compute_family == 1U);
}

TEST_CASE("Async compute decision falls back on shared graphics queue",
          "[compute][queue-policy][async-compute]")
{
    const lg::compute::ComputeQueuePolicy policy{
        .mode = lg::compute::ComputeQueueMode::graphics_shared,
        .graphics_family = 2U,
        .compute_family = 2U,
        .async_supported = false,
        .single_queue_baseline = true,
    };

    const auto decision = lg::compute::choose_async_compute_decision(
        policy, lg::compute::AsyncComputeSettings{.requested = true});

    REQUIRE_FALSE(decision.enabled);
    REQUIRE(decision.fallback_to_single_queue);
    REQUIRE(decision.graphics_family == 2U);
    REQUIRE(decision.compute_family == 2U);
}
