#include "vk/DeletionQueue.hpp"

#include <catch2/catch_test_macros.hpp>

#include <vector>

TEST_CASE("DeletionQueue flushes in reverse order and can be flushed empty",
          "[vk][deletion]")
{
    lg::vk::DeletionQueue queue{};
    std::vector<int> flushed{};

    queue.push([&flushed] { flushed.push_back(1); });
    queue.push([&flushed] { flushed.push_back(2); });
    queue.push([&flushed] { flushed.push_back(3); });

    REQUIRE(queue.size() == 3);
    queue.flush();

    REQUIRE(flushed == std::vector<int>{3, 2, 1});
    REQUIRE(queue.empty());

    queue.flush();
    REQUIRE(flushed == std::vector<int>{3, 2, 1});
}
