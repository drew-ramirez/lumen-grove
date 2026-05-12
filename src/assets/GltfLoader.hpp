#pragma once

#include "render/Mesh.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace lg::assets {

struct ImportedPrimitive {
    std::string name{};
    render::MeshData mesh{};
    std::uint32_t material_index{0};
};

struct ImportedScene {
    std::vector<ImportedPrimitive> primitives{};
};

[[nodiscard]] ImportedScene load_gltf_scene(const std::filesystem::path& path);
[[nodiscard]] render::MeshData
merge_gltf_primitives(const ImportedScene& scene);

} // namespace lg::assets