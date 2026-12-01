#pragma once

#include "scene/Scene.hpp"

#include <filesystem>
#include <string>
#include <string_view>

namespace lg::scene {

[[nodiscard]] Scene load_scene_json(std::string_view json,
                                    const SceneMeshHandles& meshes);
[[nodiscard]] Scene load_scene_file(const std::filesystem::path& path,
                                    const SceneMeshHandles& meshes);
[[nodiscard]] std::string save_scene_json(const Scene& scene,
                                          const SceneMeshHandles& meshes);
void save_scene_copy(const Scene& scene,
                     const SceneMeshHandles& meshes,
                     const std::filesystem::path& source_path,
                     const std::filesystem::path& destination_path);

} // namespace lg::scene
