#include "render/Batcher.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>

TEST_CASE("Draw batcher groups identical mesh and material keys",
          "[render][batcher]")
{
    const auto mesh = lg::render::MeshHandle{2, 1};
    const auto material = lg::render::MaterialHandle{4, 1};
    const std::array draws{
        lg::render::DrawPacket{
            .mesh_handle = mesh,
            .material_handle = material,
            .sort_key = 20,
        },
        lg::render::DrawPacket{
            .mesh_handle = mesh,
            .material_handle = material,
            .sort_key = 10,
        },
        lg::render::DrawPacket{
            .mesh_handle = lg::render::MeshHandle{7, 1},
            .material_handle = material,
            .sort_key = 30,
        },
    };

    const auto batched = lg::render::build_draw_batches(draws);

    REQUIRE(batched.instance_count() == 3);
    REQUIRE(batched.submitted_draw_count() == 2);
    REQUIRE(batched.batches[0].key.mesh == mesh);
    REQUIRE(batched.batches[0].instance_count == 2);
    REQUIRE(batched.sorted_draws[0].sort_key == 10);
    REQUIRE(batched.sorted_draws[1].sort_key == 20);
}

TEST_CASE("Draw batcher keeps unique keys as direct fallback batches",
          "[render][batcher]")
{
    const std::array draws{
        lg::render::DrawPacket{
            .mesh_handle = lg::render::MeshHandle{1, 1},
            .material_handle = lg::render::MaterialHandle{1, 1},
        },
        lg::render::DrawPacket{
            .mesh_handle = lg::render::MeshHandle{2, 1},
            .material_handle = lg::render::MaterialHandle{1, 1},
        },
        lg::render::DrawPacket{
            .mesh_handle = lg::render::MeshHandle{2, 1},
            .material_handle = lg::render::MaterialHandle{3, 1},
        },
    };

    const auto batched = lg::render::build_draw_batches(draws);

    REQUIRE(batched.instance_count() == 3);
    REQUIRE(batched.submitted_draw_count() == 3);
}
