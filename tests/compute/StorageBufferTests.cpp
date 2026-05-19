#include "compute/StorageBuffer.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <limits>
#include <type_traits>

TEST_CASE("GPU particle layout is std430 friendly", "[compute][storage-buffer]")
{
    STATIC_REQUIRE(std::is_standard_layout_v<lg::compute::GpuParticle>);
    STATIC_REQUIRE(alignof(lg::compute::GpuParticle) == 4);
    STATIC_REQUIRE(sizeof(lg::compute::GpuParticle) == 48);
    STATIC_REQUIRE(offsetof(lg::compute::GpuParticle, position_lifetime) == 0);
    STATIC_REQUIRE(offsetof(lg::compute::GpuParticle, velocity_size) == 16);
    STATIC_REQUIRE(offsetof(lg::compute::GpuParticle, color) == 32);
}

TEST_CASE("Buffer update element matches vec4 storage stride",
          "[compute][storage-buffer]")
{
    STATIC_REQUIRE(std::is_standard_layout_v<lg::compute::BufferUpdateElement>);
    STATIC_REQUIRE(sizeof(lg::compute::BufferUpdateElement) == 16);
    STATIC_REQUIRE(offsetof(lg::compute::BufferUpdateElement, value) == 0);
}

TEST_CASE("Storage buffer descriptions include readback-safe usage",
          "[compute][storage-buffer]")
{
    const auto desc = lg::compute::make_storage_buffer_desc(
        sizeof(lg::compute::GpuParticle), 1024U);

    REQUIRE(desc.element_size == sizeof(lg::compute::GpuParticle));
    REQUIRE(desc.element_count == 1024U);
    REQUIRE(desc.byte_size == sizeof(lg::compute::GpuParticle) * 1024U);
    REQUIRE((desc.usage & VK_BUFFER_USAGE_STORAGE_BUFFER_BIT) != 0U);
    REQUIRE((desc.usage & VK_BUFFER_USAGE_TRANSFER_SRC_BIT) != 0U);
    REQUIRE((desc.usage & VK_BUFFER_USAGE_TRANSFER_DST_BIT) != 0U);
}

TEST_CASE("Storage buffer size clamps overflow", "[compute][storage-buffer]")
{
    const auto max_size = std::numeric_limits<VkDeviceSize>::max();
    REQUIRE(lg::compute::storage_buffer_byte_size(max_size, 2U) == max_size);
    REQUIRE(lg::compute::storage_buffer_byte_size(16U, 0U) == 0U);
}
