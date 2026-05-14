#include "compute/GpuCulling.hpp"
#include "vk/DescriptorIndexing.hpp"

#include <catch2/catch_test_macros.hpp>

#include <string>

TEST_CASE("GPU culling selection defaults to direct draw fallback",
          "[render][gpu-driven]")
{
    const auto selection = lg::compute::select_gpu_culling_mode(
        lg::compute::GpuCullingSupport{}, false);

    REQUIRE(selection.mode == lg::compute::GpuCullingMode::direct_draw);
    REQUIRE(selection.reason.find("not requested") != std::string::npos);
}

TEST_CASE("GPU culling requires compute indirect prerequisites",
          "[render][gpu-driven]")
{
    const auto fallback = lg::compute::select_gpu_culling_mode(
        lg::compute::GpuCullingSupport{.compute_shader = true}, true);
    const auto enabled = lg::compute::select_gpu_culling_mode(
        lg::compute::GpuCullingSupport{
            .compute_shader = true,
            .storage_buffer = true,
            .indirect_draw = true,
            .synchronization2 = true,
        },
        true);

    REQUIRE(fallback.mode == lg::compute::GpuCullingMode::direct_draw);
    REQUIRE(enabled.mode == lg::compute::GpuCullingMode::gpu_culling_indirect);
}

TEST_CASE("Descriptor indexing reports bindless texture fallback reason",
          "[render][gpu-driven]")
{
    const lg::vk::DescriptorIndexingSupport unsupported{
        .runtime_descriptor_array = true,
    };
    const lg::vk::DescriptorIndexingSupport supported{
        .runtime_descriptor_array = true,
        .variable_descriptor_count = true,
        .partially_bound = true,
        .update_after_bind = true,
        .sampled_image_non_uniform_indexing = true,
    };

    REQUIRE_FALSE(lg::vk::supports_bindless_textures(unsupported));
    REQUIRE(lg::vk::descriptor_indexing_status(unsupported)
                .find("variable descriptor counts") != std::string::npos);
    REQUIRE(lg::vk::supports_bindless_textures(supported));
}
