#include "assets/SceneAssetLoader.hpp"

#include "assets/AssetManager.hpp"
#include "assets/DdsLoader.hpp"
#include "assets/ObjLoader.hpp"
#include "core/PathText.hpp"
#include "scene/SceneSerializer.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <map>
#include <set>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace lg::assets {
namespace {

[[nodiscard]] std::filesystem::path
require_asset_file(const std::filesystem::path& path, std::string_view kind)
{
    if (!std::filesystem::is_regular_file(path)) {
        throw std::runtime_error("Scene " + std::string{kind} +
                                 " file is missing: " + path_utf8(path));
    }
    return std::filesystem::canonical(path);
}

[[nodiscard]] std::string extension(const std::filesystem::path& path)
{
    auto suffix = path_utf8(path.extension());
    std::ranges::transform(suffix, suffix.begin(), [](unsigned char letter) {
        return static_cast<char>(std::tolower(letter));
    });
    return suffix;
}

struct MaterialTextureField {
    std::optional<std::uint32_t> ImportedMaterial::* imported;
    std::string scene::SceneMaterialAsset::* authored;
    TextureSemantic semantic;
};

constexpr std::array material_textures{
    MaterialTextureField{&ImportedMaterial::base_color_texture,
                         &scene::SceneMaterialAsset::base_color_texture,
                         TextureSemantic::base_color_srgb},
    MaterialTextureField{&ImportedMaterial::metallic_roughness_texture,
                         &scene::SceneMaterialAsset::metallic_roughness_texture,
                         TextureSemantic::metallic_roughness_linear},
    MaterialTextureField{&ImportedMaterial::normal_texture,
                         &scene::SceneMaterialAsset::normal_texture,
                         TextureSemantic::normal_linear},
    MaterialTextureField{&ImportedMaterial::occlusion_texture,
                         &scene::SceneMaterialAsset::occlusion_texture,
                         TextureSemantic::occlusion_linear},
    MaterialTextureField{&ImportedMaterial::emissive_texture,
                         &scene::SceneMaterialAsset::emissive_texture,
                         TextureSemantic::emissive_srgb},
};

class ImportBuilder {
  public:
    ImportBuilder(const std::filesystem::path& scene_file,
                  const scene::SceneMeshHandles& builtins)
        : directory_{std::filesystem::absolute(scene_file).parent_path()},
          result_{.scene = scene::load_scene_file(scene_file, builtins)}
    {
    }

    [[nodiscard]] SceneAssetImport build()
    {
        for (const auto& entity : result_.scene.renderables()) {
            SceneAssetImport::Binding binding{.entity = entity.id};
            MeshChoice mesh{};
            if (!entity.mesh_asset.empty()) {
                mesh = load_mesh(entity.mesh_asset);
                binding.primitive = mesh.primitive;
            }
            if (binding.primitive || !entity.material_asset.empty()) {
                binding.material = load_material(entity.material_asset, mesh);
                result_.bindings.push_back(binding);
            }
        }
        return std::move(result_);
    }

  private:
    struct GltfFile {
        std::filesystem::path path;
        ImportedScene scene;
        std::map<std::uint32_t, std::uint32_t> textures{};
        std::map<std::uint32_t, std::uint32_t> embedded{};
    };

    struct MeshChoice {
        std::size_t primitive{0};
        GltfFile* gltf{nullptr};
        std::uint32_t material{0};
    };

    [[nodiscard]] GltfFile& read_gltf(const std::filesystem::path& path)
    {
        if (const auto found = gltf_.find(path); found != gltf_.end()) {
            return found->second;
        }
        auto imported = load_gltf_scene(path);
        result_.imported.warnings.insert(result_.imported.warnings.end(),
                                         imported.warnings.begin(),
                                         imported.warnings.end());
        return gltf_.try_emplace(path, GltfFile{path, std::move(imported)})
            .first->second;
    }

    [[nodiscard]] MeshChoice load_mesh(const std::string& id)
    {
        auto [alias, new_alias] = mesh_aliases_.try_emplace(id);
        if (!new_alias) {
            return alias->second;
        }
        const auto& asset = result_.scene.assets().meshes.at(id);
        const auto authored = directory_ / asset.path;
        const auto path = require_asset_file(authored, "mesh");
        const auto suffix = extension(authored);
        GltfFile* gltf = nullptr;
        std::uint32_t index = 0;
        if (suffix == ".gltf" || suffix == ".glb") {
            gltf = &read_gltf(path);
            const auto count = gltf->scene.primitives.size();
            if (!asset.primitive && count > 1) {
                throw std::runtime_error("Scene mesh '" + id +
                                         "' must select a primitive from " +
                                         path_utf8(path));
            }
            index = asset.primitive.value_or(0);
            if (index >= count) {
                throw std::runtime_error("Scene mesh '" + id +
                                         "' has no selected glTF primitive.");
            }
        } else if (suffix != ".obj") {
            throw std::runtime_error("Unsupported scene mesh type: " +
                                     path_utf8(authored));
        } else if (asset.primitive && *asset.primitive != 0) {
            throw std::runtime_error("Scene OBJ mesh '" + id +
                                     "' has no selected primitive.");
        }

        const auto [primitive, inserted] = primitives_.try_emplace(
            std::pair{path, index}, result_.imported.primitives.size());
        const auto material =
            gltf ? gltf->scene.primitives.at(index).material_index : 0;
        if (inserted) {
            auto data = gltf ? std::move(gltf->scene.primitives.at(index).mesh)
                             : load_obj_mesh_data(path);
            result_.imported.primitives.push_back(
                ImportedPrimitive{.name = id, .mesh = std::move(data)});
            result_.mesh_sources.push_back(path);
        }
        alias->second = MeshChoice{primitive->second, gltf, material};
        return alias->second;
    }

    [[nodiscard]] std::size_t load_material(const std::string& id,
                                            const MeshChoice& mesh)
    {
        const auto key =
            std::tuple{id,
                       mesh.gltf ? mesh.gltf->path : std::filesystem::path{},
                       mesh.material};
        const auto [cached, inserted] =
            materials_.try_emplace(key, result_.imported.materials.size());
        if (!inserted) {
            return cached->second;
        }

        auto material = mesh.gltf
                            ? mesh.gltf->scene.materials.at(mesh.material)
                            : ImportedMaterial{.name = "Scene Default Material",
                                               .metallic_factor = 0.0F};
        const auto* overrides =
            id.empty() ? nullptr : &result_.scene.assets().materials.at(id);
        if (overrides != nullptr) {
            material.name = id;
            material.base_color_factor =
                overrides->base_color.value_or(material.base_color_factor);
            material.metallic_factor =
                overrides->metallic.value_or(material.metallic_factor);
            material.roughness_factor =
                overrides->roughness.value_or(material.roughness_factor);
            material.emissive_factor =
                overrides->emissive.value_or(material.emissive_factor);
        }
        for (const auto& field : material_textures) {
            auto& texture = material.*field.imported;
            if (overrides != nullptr && !(overrides->*field.authored).empty()) {
                texture =
                    load_texture(overrides->*field.authored, field.semantic);
            } else if (mesh.gltf != nullptr && texture) {
                texture = load_gltf_texture(*mesh.gltf, *texture);
            }
        }
        result_.imported.materials.push_back(std::move(material));
        return cached->second;
    }

    [[nodiscard]] std::uint32_t load_texture(const std::string& id,
                                             TextureSemantic semantic)
    {
        const auto path = require_asset_file(
            directory_ / result_.scene.assets().textures.at(id), "texture");
        const auto [cached, inserted] = textures_.try_emplace(
            std::pair{path, semantic},
            static_cast<std::uint32_t>(result_.imported.textures.size()));
        if (inserted) {
            result_.imported.textures.push_back(
                ImportedTexture{.source_path = path, .semantic = semantic});
        }
        return cached->second;
    }

    [[nodiscard]] std::uint32_t load_gltf_texture(GltfFile& file,
                                                  std::uint32_t index)
    {
        const auto [cached, inserted] = file.textures.try_emplace(
            index,
            static_cast<std::uint32_t>(result_.imported.textures.size()));
        if (!inserted) {
            return cached->second;
        }
        auto texture = file.scene.textures.at(index);
        if (texture.embedded_image) {
            const auto [image, new_image] = file.embedded.try_emplace(
                *texture.embedded_image,
                static_cast<std::uint32_t>(
                    result_.imported.embedded_images.size()));
            if (new_image) {
                result_.imported.embedded_images.push_back(std::move(
                    file.scene.embedded_images.at(*texture.embedded_image)));
            }
            texture.embedded_image = image->second;
        } else {
            if (texture.source_path.empty()) {
                throw std::runtime_error("Scene mesh uses an unsupported glTF "
                                         "texture source in " +
                                         path_utf8(file.path));
            }
            if (!std::filesystem::is_regular_file(texture.source_path)) {
                const auto sidecar = dds_sidecar_path(texture.source_path);
                if (std::filesystem::is_regular_file(sidecar)) {
                    texture.source_path = sidecar;
                }
            }
            texture.source_path =
                require_asset_file(texture.source_path, "glTF texture");
        }
        result_.imported.textures.push_back(std::move(texture));
        return cached->second;
    }

    std::filesystem::path directory_;
    SceneAssetImport result_;
    std::map<std::filesystem::path, GltfFile> gltf_{};
    std::map<std::pair<std::filesystem::path, std::uint32_t>, std::size_t>
        primitives_{};
    std::map<std::string, MeshChoice> mesh_aliases_{};
    std::map<std::tuple<std::string, std::filesystem::path, std::uint32_t>,
             std::size_t>
        materials_{};
    std::map<std::pair<std::filesystem::path, TextureSemantic>, std::uint32_t>
        textures_{};
};

} // namespace

SceneAssetImport
read_scene_asset_import(const std::filesystem::path& scene_file,
                        const scene::SceneMeshHandles& builtins)
{
    return ImportBuilder{scene_file, builtins}.build();
}

void validate_scene_file_assets(const std::filesystem::path& scene_file,
                                const scene::SceneMeshHandles& builtins)
{
    const auto plan = read_scene_asset_import(scene_file, builtins);
    std::set<std::filesystem::path> validated;
    for (const auto& texture : plan.imported.textures) {
        if (texture.embedded_image ||
            !validated.insert(texture.source_path).second) {
            continue;
        }
        if (is_dds_image_path(texture.source_path)) {
            (void)load_dds_image(texture.source_path);
        } else {
            (void)load_rgba8_image(texture.source_path);
        }
    }
}

} // namespace lg::assets
