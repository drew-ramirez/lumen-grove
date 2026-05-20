#include "raytracing/AccelerationStructure.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Acceleration structure ownership accepts valid BDA buffers",
          "[raytracing][as]")
{
    const lg::rt::AccelerationStructureAllocationDesc allocation{
        .storage =
            {
                .handle = reinterpret_cast<VkBuffer>(0x1),
                .device_address = 0x1000U,
                .size_bytes = 4096U,
                .usage =
                    VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR |
                    VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
                .debug_name = "Test BLAS storage",
            },
        .scratch =
            {
                .handle = reinterpret_cast<VkBuffer>(0x2),
                .device_address = 0x2000U,
                .size_bytes = 2048U,
                .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                         VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
                .debug_name = "Test BLAS scratch",
            },
        .required_scratch_alignment = 256U,
        .debug_name = "Test BLAS",
    };

    const auto check =
        lg::rt::validate_acceleration_structure_allocation(allocation);

    REQUIRE(check.valid);
    REQUIRE(check.errors.empty());
}

TEST_CASE(
    "Acceleration structure ownership rejects missing usage and alignment",
    "[raytracing][as]")
{
    const lg::rt::AccelerationStructureAllocationDesc allocation{
        .storage =
            {
                .handle = reinterpret_cast<VkBuffer>(0x1),
                .device_address = 0U,
                .size_bytes = 0U,
                .usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
            },
        .scratch =
            {
                .handle = reinterpret_cast<VkBuffer>(0x2),
                .device_address = 0x2010U,
                .size_bytes = 2048U,
                .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
            },
        .required_scratch_alignment = 256U,
    };

    const auto check =
        lg::rt::validate_acceleration_structure_allocation(allocation);

    REQUIRE_FALSE(check.valid);
    REQUIRE(check.errors.size() >= 5U);
}
