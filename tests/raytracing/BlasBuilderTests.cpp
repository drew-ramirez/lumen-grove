#include "raytracing/BlasBuilder.hpp"

#include "render/Mesh.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("BLAS mesh input maps renderer mesh buffer metadata",
          "[raytracing][blas]")
{
    const auto input = lg::rt::make_blas_mesh_input(
        lg::render::MeshHandle{3U, 1U},
        0x1000U,
        0x2000U,
        24U,
        36U,
        static_cast<std::uint32_t>(sizeof(lg::render::Vertex)));

    const auto check = lg::rt::validate_blas_mesh_input(input);

    REQUIRE(input.triangle_count == 12U);
    REQUIRE(input.opaque);
    REQUIRE(input.vertex_stride == sizeof(lg::render::Vertex));
    REQUIRE(check.valid);
}

TEST_CASE("BLAS mesh input rejects missing addresses and malformed indices",
          "[raytracing][blas]")
{
    auto input = lg::rt::make_blas_mesh_input(
        lg::render::MeshHandle{}, 0U, 0U, 0U, 10U, 0U, false);
    input.triangle_count = 99U;

    const auto check = lg::rt::validate_blas_mesh_input(input);

    REQUIRE_FALSE(input.opaque);
    REQUIRE_FALSE(check.valid);
    REQUIRE(check.errors.size() >= 6U);
}
