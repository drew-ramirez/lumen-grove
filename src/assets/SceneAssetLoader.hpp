#pragma once

#include "assets/GltfLoader.hpp"
#include "scene/Scene.hpp"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <vector>

namespace lg::assets {

struct SceneAssetImport {
    struct Binding {
        scene::EntityId entity{};
        std::optional<std::size_t> primitive{};
        std::optional<std::size_t> material{};
    };

    scene::Scene scene{};
    ImportedScene imported{};
    std::vector<Binding> bindings{};
    std::vector<std::filesystem::path> mesh_sources{};
};

[[nodiscard]] SceneAssetImport
read_scene_asset_import(const std::filesystem::path& scene_file,
                        const scene::SceneMeshHandles& builtins);

} // namespace lg::assets
