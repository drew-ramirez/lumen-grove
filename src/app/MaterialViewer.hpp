#pragma once

#include "render/Materials.hpp"
#include "scene/Scene.hpp"

#include <filesystem>
#include <span>
#include <string_view>

#include <glm/vec3.hpp>

namespace lg {

struct MaterialViewerPreset {
    std::string_view name{};
    render::MaterialGpuData material{};
    glm::vec3 light_direction{-0.35F, -0.85F, -0.4F};
    float exposure{1.0F};
};

[[nodiscard]] std::span<const MaterialViewerPreset>
material_viewer_presets() noexcept;
[[nodiscard]] std::filesystem::path material_viewer_preset_path();
[[nodiscard]] scene::Scene
create_material_viewer_scene(const scene::SceneMeshHandles& meshes);

} // namespace lg
