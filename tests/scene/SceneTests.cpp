#include "scene/Scene.hpp"

#include "render/Mesh.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>

TEST_CASE("Demo scene produces deterministic draw packets", "[scene]")
{
    const lg::render::Mesh cube{};
    const lg::render::Mesh sphere{};
    const lg::render::Mesh obj{};
    const lg::render::Mesh gltf{};
    const lg::scene::MeshRegistry registry{
        .cube = cube,
        .sphere = sphere,
        .obj_model = obj,
        .gltf_model = gltf,
    };
    auto scene = lg::scene::create_demo_scene();

    const auto first = scene.build_draw_packets(registry, 0.0);
    const auto second = scene.build_draw_packets(registry, 0.0);

    REQUIRE(scene.renderable_count() == 10);
    REQUIRE(first.size() == scene.renderable_count());
    REQUIRE(second.size() == first.size());
    for (std::size_t index = 0; index < first.size(); ++index) {
        REQUIRE(first[index].sort_key == second[index].sort_key);
        REQUIRE(first[index].mesh == second[index].mesh);
    }
}

TEST_CASE("Removing a scene object removes one draw packet", "[scene]")
{
    const lg::render::Mesh cube{};
    const lg::render::Mesh sphere{};
    const lg::render::Mesh obj{};
    const lg::render::Mesh gltf{};
    const lg::scene::MeshRegistry registry{
        .cube = cube,
        .sphere = sphere,
        .obj_model = obj,
        .gltf_model = gltf,
    };
    auto scene = lg::scene::create_demo_scene();
    const auto original_count = scene.renderable_count();

    REQUIRE(scene.remove("simple_pyramid"));

    const auto draws = scene.build_draw_packets(registry, 0.0);
    REQUIRE(scene.renderable_count() == original_count - 1U);
    REQUIRE(draws.size() == original_count - 1U);
}
