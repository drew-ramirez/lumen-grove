#include "assets/AssetManager.hpp"

#include "assets/AssetPaths.hpp"
#include "assets/GltfLoader.hpp"
#include "assets/ImageLoader.hpp"
#include "assets/ObjLoader.hpp"
#include "render/Lighting.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <iomanip>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace lg::assets {
namespace {

[[nodiscard]] std::uint32_t next_generation(std::uint32_t generation) noexcept
{
    return generation == 0U ? 1U : generation + 1U;
}

[[nodiscard]] std::string cheap_content_hash(const std::filesystem::path& path)
{
    if (path.empty()) {
        return {};
    }

    std::error_code error{};
    const auto size = std::filesystem::file_size(path, error);
    if (error) {
        return {};
    }

    const auto stamp = std::filesystem::last_write_time(path, error);
    const auto stamp_count = error ? 0 : stamp.time_since_epoch().count();
    const auto input = path.generic_string() + "#" + std::to_string(size) +
                       "#" + std::to_string(stamp_count);
    const auto hash = std::hash<std::string>{}(input);

    std::ostringstream stream{};
    stream << std::hex << hash;
    return stream.str();
}

[[nodiscard]] std::filesystem::path
imported_texture_path(const ImportedScene& scene,
                      std::optional<std::uint32_t> texture)
{
    if (!texture || *texture >= scene.textures.size()) {
        return {};
    }
    return scene.textures[*texture].source_path;
}

} // namespace

std::string_view asset_kind_name(AssetKind kind) noexcept
{
    switch (kind) {
    case AssetKind::mesh:
        return "mesh";
    case AssetKind::texture:
        return "texture";
    case AssetKind::cubemap:
        return "cubemap";
    case AssetKind::material:
        return "material";
    case AssetKind::scene:
        return "scene";
    case AssetKind::pipeline:
        return "pipeline";
    case AssetKind::image:
        return "image";
    }
    return "unknown";
}

MaterialViewerAssetPaths material_viewer_asset_paths()
{
    return MaterialViewerAssetPaths{
        .obj_model = asset_path("models/simple_pyramid.obj"),
        .gltf_model = asset_path("models/gltf/boombox/BoomBox.gltf"),
        .fallback_base_color_texture = asset_path("textures/checker.ppm"),
        .fallback_normal_texture = asset_path("textures/flat_normal.ppm"),
    };
}

AssetManager::AssetManager(const vk::Device& device,
                           const vk::Allocator& allocator)
    : device_{&device}, allocator_{&allocator}
{
}

MaterialViewerAssets AssetManager::load_material_viewer_assets()
{
    if (device_ == nullptr || allocator_ == nullptr) {
        throw std::runtime_error(
            "Cannot load material viewer assets without Vulkan resources.");
    }

    const auto paths = material_viewer_asset_paths();

    MaterialViewerAssets assets{};
    assets.meshes.cube =
        add_mesh("Cube", render::create_cube_mesh(*allocator_, *device_));
    assets.meshes.sphere =
        add_mesh("Material Sphere",
                 render::create_uv_sphere_mesh(*allocator_, *device_));
    assets.meshes.obj_model = add_mesh(
        "Simple Pyramid",
        render::create_mesh_from_data(*allocator_,
                                      *device_,
                                      load_obj_mesh_data(paths.obj_model),
                                      "Simple Pyramid"),
        paths.obj_model);

    const auto imported_gltf = load_gltf_scene(paths.gltf_model);
    assets.meshes.gltf_model = add_mesh(
        "Boom Box glTF",
        render::create_mesh_from_data(*allocator_,
                                      *device_,
                                      merge_gltf_primitives(imported_gltf),
                                      "Boom Box glTF"),
        paths.gltf_model);

    render::MaterialGpuData material{};
    material.base_color = {0.92F, 0.96F, 1.0F, 1.0F};
    std::filesystem::path base_color_texture_path{};
    std::filesystem::path normal_texture_path{};
    if (!imported_gltf.materials.empty()) {
        const auto& first_material = imported_gltf.materials.front();
        material = material_gpu_data(first_material);
        base_color_texture_path = imported_texture_path(
            imported_gltf, first_material.base_color_texture);
        normal_texture_path =
            imported_texture_path(imported_gltf, first_material.normal_texture);
    }
    if (base_color_texture_path.empty()) {
        base_color_texture_path = paths.fallback_base_color_texture;
    }
    if (normal_texture_path.empty()) {
        normal_texture_path = paths.fallback_normal_texture;
    }
    assets.material =
        add_material("Material Viewer Material", material, paths.gltf_model);

    assets.base_color_texture =
        add_texture("Material Viewer Base Color Texture",
                    render::Texture{*allocator_,
                                    *device_,
                                    load_rgba8_image(base_color_texture_path),
                                    "Material Viewer Base Color Texture"},
                    base_color_texture_path);
    assets.normal_texture =
        add_texture("Material Viewer Normal Texture",
                    render::Texture{*allocator_,
                                    *device_,
                                    load_rgba8_image(normal_texture_path),
                                    "Material Viewer Normal Texture",
                                    render::TextureColorSpace::linear},
                    normal_texture_path);
    assets.brdf_lut_texture =
        add_texture("Generated BRDF LUT",
                    render::Texture{*allocator_,
                                    *device_,
                                    render::create_brdf_lut_image(),
                                    "Generated BRDF LUT",
                                    render::TextureColorSpace::linear});

    return assets;
}

render::MeshHandle AssetManager::add_mesh(std::string_view name,
                                          render::Mesh mesh,
                                          std::filesystem::path source_path)
{
    return insert<render::MeshHandle>(
        meshes_,
        std::move(mesh),
        make_debug_record(AssetKind::mesh, name, std::move(source_path), 1U));
}

render::TextureHandle
AssetManager::add_texture(std::string_view name,
                          render::Texture texture,
                          std::filesystem::path source_path)
{
    return insert<render::TextureHandle>(
        textures_,
        std::move(texture),
        make_debug_record(
            AssetKind::texture, name, std::move(source_path), 1U));
}

render::CubemapHandle
AssetManager::add_cubemap(std::string_view name,
                          render::CubemapTexture cubemap,
                          std::filesystem::path source_path)
{
    return insert<render::CubemapHandle>(
        cubemaps_,
        std::move(cubemap),
        make_debug_record(
            AssetKind::cubemap, name, std::move(source_path), 1U));
}

render::MaterialHandle
AssetManager::add_material(std::string_view name,
                           render::MaterialGpuData material,
                           std::filesystem::path source_path)
{
    return insert<render::MaterialHandle>(
        materials_,
        material,
        make_debug_record(
            AssetKind::material, name, std::move(source_path), 1U));
}

render::SceneHandle AssetManager::add_scene(std::string_view name,
                                            scene::Scene scene,
                                            std::filesystem::path source_path)
{
    return insert<render::SceneHandle>(
        scenes_,
        std::move(scene),
        make_debug_record(AssetKind::scene, name, std::move(source_path), 1U));
}

render::PipelineHandle
AssetManager::register_pipeline(std::string_view name,
                                std::filesystem::path source_path)
{
    return insert<render::PipelineHandle>(
        pipelines_,
        std::monostate{},
        make_debug_record(
            AssetKind::pipeline, name, std::move(source_path), 1U));
}

render::ImageHandle
AssetManager::register_image(std::string_view name,
                             std::filesystem::path source_path)
{
    return insert<render::ImageHandle>(
        images_,
        std::monostate{},
        make_debug_record(AssetKind::image, name, std::move(source_path), 1U));
}

render::MeshHandle AssetManager::replace_mesh(render::MeshHandle handle,
                                              std::string_view name,
                                              render::Mesh mesh,
                                              std::filesystem::path source_path)
{
    if (handle.index() >= meshes_.size()) {
        throw std::runtime_error("Cannot replace an unknown mesh handle.");
    }

    auto& slot = meshes_[handle.index()];
    const auto generation = next_generation(slot.debug.generation);
    slot.resource = std::move(mesh);
    slot.debug = make_debug_record(
        AssetKind::mesh, name, std::move(source_path), generation);
    return render::MeshHandle{handle.index(), generation};
}

void AssetManager::destroy(render::MeshHandle handle) noexcept
{
    destroy_slot(meshes_, handle);
}

void AssetManager::destroy(render::TextureHandle handle) noexcept
{
    destroy_slot(textures_, handle);
}

void AssetManager::destroy(render::CubemapHandle handle) noexcept
{
    destroy_slot(cubemaps_, handle);
}

void AssetManager::destroy(render::MaterialHandle handle) noexcept
{
    destroy_slot(materials_, handle);
}

void AssetManager::destroy(render::SceneHandle handle) noexcept
{
    destroy_slot(scenes_, handle);
}

void AssetManager::destroy(render::PipelineHandle handle) noexcept
{
    destroy_slot(pipelines_, handle);
}

void AssetManager::destroy(render::ImageHandle handle) noexcept
{
    destroy_slot(images_, handle);
}

const render::Mesh* AssetManager::mesh(render::MeshHandle handle) const noexcept
{
    return resolve(meshes_, handle);
}

const render::Texture*
AssetManager::texture(render::TextureHandle handle) const noexcept
{
    return resolve(textures_, handle);
}

const render::CubemapTexture*
AssetManager::cubemap(render::CubemapHandle handle) const noexcept
{
    return resolve(cubemaps_, handle);
}

render::MaterialGpuData*
AssetManager::material(render::MaterialHandle handle) noexcept
{
    return resolve(materials_, handle);
}

const render::MaterialGpuData*
AssetManager::material(render::MaterialHandle handle) const noexcept
{
    return resolve(materials_, handle);
}

scene::Scene* AssetManager::scene(render::SceneHandle handle) noexcept
{
    return resolve(scenes_, handle);
}

const scene::Scene*
AssetManager::scene(render::SceneHandle handle) const noexcept
{
    return resolve(scenes_, handle);
}

bool AssetManager::is_alive(render::MeshHandle handle) const noexcept
{
    return mesh(handle) != nullptr;
}

bool AssetManager::is_alive(render::TextureHandle handle) const noexcept
{
    return texture(handle) != nullptr;
}

bool AssetManager::is_alive(render::MaterialHandle handle) const noexcept
{
    return material(handle) != nullptr;
}

bool AssetManager::is_alive(render::SceneHandle handle) const noexcept
{
    return scene(handle) != nullptr;
}

AssetDebugSnapshot AssetManager::debug_snapshot() const
{
    AssetDebugSnapshot snapshot{};
    const auto append = [&snapshot](const auto& slots) {
        for (const auto& slot : slots) {
            snapshot.records.push_back(slot.debug);
        }
    };

    append(meshes_);
    append(textures_);
    append(cubemaps_);
    append(materials_);
    append(scenes_);
    append(pipelines_);
    append(images_);

    std::stable_sort(
        snapshot.records.begin(),
        snapshot.records.end(),
        [](const AssetDebugRecord& left, const AssetDebugRecord& right) {
            if (left.kind != right.kind) {
                return asset_kind_name(left.kind) < asset_kind_name(right.kind);
            }
            return left.name < right.name;
        });
    return snapshot;
}

std::size_t AssetManager::live_asset_count() const noexcept
{
    const auto count_alive = [](const auto& slots) {
        return static_cast<std::size_t>(
            std::count_if(slots.begin(), slots.end(), [](const auto& slot) {
                return slot.debug.alive;
            }));
    };
    return count_alive(meshes_) + count_alive(textures_) +
           count_alive(cubemaps_) + count_alive(materials_) +
           count_alive(scenes_) + count_alive(pipelines_) +
           count_alive(images_);
}

std::size_t AssetManager::live_pipeline_count() const noexcept
{
    return static_cast<std::size_t>(std::count_if(
        pipelines_.begin(), pipelines_.end(), [](const auto& slot) {
            return slot.debug.alive;
        }));
}

template <typename Handle, typename Resource>
Handle AssetManager::insert(std::vector<Slot<Resource>>& slots,
                            Resource resource,
                            AssetDebugRecord debug)
{
    for (std::size_t index = 0; index < slots.size(); ++index) {
        auto& slot = slots[index];
        if (!slot.debug.alive) {
            debug.generation = next_generation(slot.debug.generation);
            slot.resource = std::move(resource);
            slot.debug = std::move(debug);
            return Handle{static_cast<std::uint32_t>(index),
                          slot.debug.generation};
        }
    }

    slots.push_back(Slot<Resource>{
        .resource = std::move(resource),
        .debug = std::move(debug),
    });
    return Handle{static_cast<std::uint32_t>(slots.size() - 1U),
                  slots.back().debug.generation};
}

template <typename Handle, typename Resource>
Resource* AssetManager::resolve(std::vector<Slot<Resource>>& slots,
                                Handle handle) noexcept
{
    if (!handle.is_valid() || handle.index() >= slots.size()) {
        return nullptr;
    }

    auto& slot = slots[handle.index()];
    if (!slot.debug.alive || slot.debug.generation != handle.generation()) {
        return nullptr;
    }
    return &slot.resource;
}

template <typename Handle, typename Resource>
const Resource* AssetManager::resolve(const std::vector<Slot<Resource>>& slots,
                                      Handle handle) const noexcept
{
    if (!handle.is_valid() || handle.index() >= slots.size()) {
        return nullptr;
    }

    const auto& slot = slots[handle.index()];
    if (!slot.debug.alive || slot.debug.generation != handle.generation()) {
        return nullptr;
    }
    return &slot.resource;
}

template <typename Handle, typename Resource>
void AssetManager::destroy_slot(std::vector<Slot<Resource>>& slots,
                                Handle handle) noexcept
{
    if (!handle.is_valid() || handle.index() >= slots.size()) {
        return;
    }

    auto& slot = slots[handle.index()];
    if (slot.debug.generation != handle.generation()) {
        return;
    }

    slot.resource = Resource{};
    slot.debug.alive = false;
    slot.debug.generation = next_generation(slot.debug.generation);
}

AssetDebugRecord
AssetManager::make_debug_record(AssetKind kind,
                                std::string_view name,
                                std::filesystem::path source_path,
                                std::uint32_t generation,
                                bool alive) const
{
    const auto hash = cheap_content_hash(source_path);
    return AssetDebugRecord{
        .kind = kind,
        .name = std::string{name},
        .source_path = std::move(source_path),
        .content_hash = hash,
        .generation = generation,
        .alive = alive,
        .last_error = {},
    };
}

} // namespace lg::assets
