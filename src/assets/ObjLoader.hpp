#pragma once

#include "render/Mesh.hpp"

#include <filesystem>

namespace lg::assets {

[[nodiscard]] render::MeshData
load_obj_mesh_data(const std::filesystem::path& path);

} // namespace lg::assets
