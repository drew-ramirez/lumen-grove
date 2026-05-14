#include "assets/AssetManager.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <string>

TEST_CASE("Asset handles reject stale generations", "[assets][handles]")
{
    lg::assets::AssetManager assets{};
    const auto first = assets.add_mesh("test mesh", lg::render::Mesh{});

    REQUIRE(assets.is_alive(first));
    assets.destroy(first);
    REQUIRE_FALSE(assets.is_alive(first));

    const auto second =
        assets.add_mesh("test mesh reloaded", lg::render::Mesh{});

    REQUIRE(second.index() == first.index());
    REQUIRE(second.generation() > first.generation());
    REQUIRE(assets.is_alive(second));
    REQUIRE_FALSE(assets.is_alive(first));
}

TEST_CASE("Asset debug snapshot lists renderer resource types",
          "[assets][debug]")
{
    lg::assets::AssetManager assets{};
    (void)assets.add_mesh("Material Sphere", lg::render::Mesh{});
    (void)assets.add_texture("Checker Base Color Texture",
                             lg::render::Texture{});
    (void)assets.add_material("Material Viewer Material",
                              lg::render::MaterialGpuData{});
    (void)assets.add_scene("Material Viewer Scene", lg::scene::Scene{});
    (void)assets.register_pipeline("Mesh Opaque Pipeline");

    const auto snapshot = assets.debug_snapshot();
    const auto has_name = [&snapshot](std::string name) {
        return std::any_of(snapshot.records.begin(),
                           snapshot.records.end(),
                           [&name](const auto& record) {
                               return record.name == name && record.alive;
                           });
    };

    REQUIRE(has_name("Material Sphere"));
    REQUIRE(has_name("Checker Base Color Texture"));
    REQUIRE(has_name("Material Viewer Material"));
    REQUIRE(has_name("Material Viewer Scene"));
    REQUIRE(has_name("Mesh Opaque Pipeline"));
    REQUIRE(assets.live_asset_count() == 5);
    REQUIRE(assets.live_pipeline_count() == 1);
}
