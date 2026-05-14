#include "scene/Scene.hpp"

#include "render/Mesh.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>

namespace {

struct TestMeshes {
    lg::render::Mesh cube{};
    lg::render::Mesh sphere{};
    lg::render::Mesh obj{};
    lg::render::Mesh gltf{};
    lg::scene::SceneMeshHandles handles{
        .cube = lg::render::MeshHandle{0, 1},
        .sphere = lg::render::MeshHandle{1, 1},
        .obj_model = lg::render::MeshHandle{2, 1},
        .gltf_model = lg::render::MeshHandle{3, 1},
    };

    [[nodiscard]] const lg::render::Mesh*
    resolve(lg::render::MeshHandle handle) const
    {
        if (handle == handles.cube) {
            return &cube;
        }
        if (handle == handles.sphere) {
            return &sphere;
        }
        if (handle == handles.obj_model) {
            return &obj;
        }
        if (handle == handles.gltf_model) {
            return &gltf;
        }
        return nullptr;
    }
};

} // namespace

TEST_CASE("Demo scene produces deterministic draw packets", "[scene]")
{
    const TestMeshes meshes{};
    auto scene = lg::scene::create_demo_scene(meshes.handles);
    const auto resolver = [&meshes](lg::render::MeshHandle handle) {
        return meshes.resolve(handle);
    };

    const auto first = scene.build_draw_packets(resolver, 0.0);
    const auto second = scene.build_draw_packets(resolver, 0.0);

    REQUIRE(scene.renderable_count() == 10);
    REQUIRE(first.size() == scene.renderable_count());
    REQUIRE(second.size() == first.size());
    for (std::size_t index = 0; index < first.size(); ++index) {
        REQUIRE(first[index].sort_key == second[index].sort_key);
        REQUIRE(first[index].mesh == second[index].mesh);
        REQUIRE(first[index].mesh_handle == second[index].mesh_handle);
    }
}

TEST_CASE("Removing a scene object removes one draw packet", "[scene]")
{
    const TestMeshes meshes{};
    auto scene = lg::scene::create_demo_scene(meshes.handles);
    const auto original_count = scene.renderable_count();

    REQUIRE(scene.remove("simple_pyramid"));

    const auto draws = scene.build_draw_packets(
        [&meshes](lg::render::MeshHandle handle) {
            return meshes.resolve(handle);
        },
        0.0);
    REQUIRE(scene.renderable_count() == original_count - 1U);
    REQUIRE(draws.size() == original_count - 1U);
}
