#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace lg::scene {

struct SceneMeshAsset {
    std::filesystem::path path{};
    std::optional<std::uint32_t> primitive{};
};

struct SceneMaterialAsset {
    std::optional<glm::vec4> base_color{};
    std::optional<float> metallic{};
    std::optional<float> roughness{};
    std::optional<glm::vec3> emissive{};
    std::string base_color_texture{};
    std::string metallic_roughness_texture{};
    std::string normal_texture{};
    std::string occlusion_texture{};
    std::string emissive_texture{};
};

struct SceneAssetCatalog {
    std::map<std::string, SceneMeshAsset> meshes{};
    std::map<std::string, std::filesystem::path> textures{};
    std::map<std::string, SceneMaterialAsset> materials{};
};

struct SceneMetadata {
    std::string name{};
    std::string author{};
    std::string generator{};
    std::filesystem::path environment{};
    std::optional<float> exposure{};
};

} // namespace lg::scene
