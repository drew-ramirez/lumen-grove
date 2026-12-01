#include "vk/DeletionQueue.hpp"

#include <catch2/catch_test_macros.hpp>

#include <vector>

TEST_CASE("Deferred deletion waits for the submission that used the resource",
          "[vk][deletion]")
{
    lg::vk::DeferredDeletionQueue queue{};
    std::vector<int> flushed{};

    queue.retire(3, [&flushed] { flushed.push_back(1); });
    queue.retire(5, [&flushed] { flushed.push_back(2); });
    queue.retire(3, [&flushed] { flushed.push_back(3); });

    REQUIRE(queue.size() == 3);
    queue.collect(2);
    REQUIRE(flushed.empty());
    queue.collect(3);
    REQUIRE(flushed == std::vector<int>{3, 1});
    REQUIRE(queue.size() == 1);
    queue.collect(5);

    REQUIRE(flushed == std::vector<int>{3, 1, 2});
    REQUIRE(queue.empty());

    queue.collect(5);
    REQUIRE(flushed == std::vector<int>{3, 1, 2});
}
