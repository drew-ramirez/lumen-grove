#pragma once

#include "render/Handle.hpp"
#include "render/Materials.hpp"
#include "render/Mesh.hpp"
#include "render/Texture.hpp"
#include "scene/Scene.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <glm/vec4.hpp>

namespace lg::vk {
class Allocator;
class Device;
class DeferredDeletionQueue;
} // namespace lg::vk

namespace lg::assets {

enum class AssetKind {
    mesh,
    texture,
    cubemap,
    material,
    scene,
    pipeline,
    image,
    bundle,
};

[[nodiscard]] std::string_view asset_kind_name(AssetKind kind) noexcept;

struct AssetDebugRecord {
    AssetKind kind{AssetKind::mesh};
    std::string name{};
    std::filesystem::path source_path{};
    std::string content_hash{};
    std::uint32_t generation{0};
    bool alive{false};
    std::string last_error{};
};

struct AssetDebugSnapshot {
    std::vector<AssetDebugRecord> records{};
};

struct MaterialViewerAssets {
    scene::SceneMeshHandles meshes{};
    render::TextureHandle base_color_texture{};
    render::TextureHandle metallic_roughness_texture{};
    render::TextureHandle normal_texture{};
    render::TextureHandle occlusion_texture{};
    render::TextureHandle emissive_texture{};
    render::TextureHandle brdf_lut_texture{};
    render::MaterialHandle material{};
};

struct MaterialViewerAssetPaths {
    std::filesystem::path obj_model{};
    std::filesystem::path gltf_model{};
    std::filesystem::path fallback_base_color_texture{};
    std::filesystem::path fallback_normal_texture{};
};

[[nodiscard]] MaterialViewerAssetPaths material_viewer_asset_paths();

struct ImportedScene;
struct SceneAssetImport;
struct AssetBundleTag {};
using AssetBundleHandle = render::Handle<AssetBundleTag>;

struct GltfSceneStats {
    std::uint32_t primitive_count{0};
    std::uint32_t material_count{0};
    std::uint32_t texture_count{0};
    glm::vec4 bounds_sphere{0.0F, 0.0F, 0.0F, 1.0F};
};

struct GltfScenePlan {
    scene::Scene scene{};
    GltfSceneStats stats{};
    std::vector<std::string> warnings{};
};

struct GltfSceneAssets {
    AssetBundleHandle bundle{};
    render::SceneHandle scene{};
    std::vector<render::MeshHandle> primitive_meshes{};
    std::vector<render::MaterialHandle> materials{};
    std::vector<render::TextureHandle> textures{};
    GltfSceneStats stats{};
    std::vector<std::string> warnings{};
};

[[nodiscard]] GltfScenePlan
plan_gltf_render_scene(const ImportedScene& imported,
                       std::span<const render::MeshHandle> primitive_meshes,
                       std::span<const render::MaterialHandle> materials);

void validate_scene_file_assets(const std::filesystem::path& scene_file,
                                const scene::SceneMeshHandles& builtins);

class AssetManager {
  public:
    AssetManager() = default;
    AssetManager(const vk::Device& device, const vk::Allocator& allocator);

    AssetManager(const AssetManager&) = delete;
    AssetManager& operator=(const AssetManager&) = delete;
    AssetManager(AssetManager&&) = delete;
    AssetManager& operator=(AssetManager&&) = delete;

    [[nodiscard]] MaterialViewerAssets load_material_viewer_assets();
    [[nodiscard]] GltfSceneAssets
    load_gltf_scene_assets(const std::filesystem::path& path);
    [[nodiscard]] GltfSceneAssets
    load_scene_assets(const std::filesystem::path& scene_file,
                      const scene::SceneMeshHandles& builtins);
    [[nodiscard]] GltfSceneAssets
    upload_gltf_scene_assets(const ImportedScene& imported,
                             const std::filesystem::path& path);
    // A zero serial means that no frame has referenced the bundle.
    [[nodiscard]] bool unload_bundle(AssetBundleHandle bundle,
                                     vk::DeferredDeletionQueue& deletions,
                                     std::uint64_t last_submission);

    [[nodiscard]] render::MeshHandle
    add_mesh(std::string_view name,
             render::Mesh mesh,
             std::filesystem::path source_path = {});
    [[nodiscard]] render::TextureHandle
    add_texture(std::string_view name,
                render::Texture texture,
                std::filesystem::path source_path = {});
    [[nodiscard]] render::CubemapHandle
    add_cubemap(std::string_view name,
                render::CubemapTexture cubemap,
                std::filesystem::path source_path = {});
    [[nodiscard]] render::MaterialHandle
    add_material(std::string_view name,
                 render::MaterialGpuData material,
                 std::filesystem::path source_path = {});
    [[nodiscard]] render::MaterialHandle
    add_material(std::string_view name,
                 render::MaterialDesc material,
                 std::filesystem::path source_path = {});
    [[nodiscard]] render::SceneHandle
    add_scene(std::string_view name,
              scene::Scene scene,
              std::filesystem::path source_path = {});
    [[nodiscard]] render::PipelineHandle
    register_pipeline(std::string_view name,
                      std::filesystem::path source_path = {});
    [[nodiscard]] render::ImageHandle
    register_image(std::string_view name,
                   std::filesystem::path source_path = {});

    [[nodiscard]] render::MeshHandle
    replace_mesh(render::MeshHandle handle,
                 std::string_view name,
                 render::Mesh mesh,
                 std::filesystem::path source_path = {});
    void destroy(render::MeshHandle handle) noexcept;
    void destroy(render::TextureHandle handle) noexcept;
    void destroy(render::CubemapHandle handle) noexcept;
    void destroy(render::MaterialHandle handle) noexcept;
    void destroy(render::SceneHandle handle) noexcept;
    void destroy(render::PipelineHandle handle) noexcept;
    void destroy(render::ImageHandle handle) noexcept;

    [[nodiscard]] const render::Mesh*
    mesh(render::MeshHandle handle) const noexcept;
    [[nodiscard]] const render::Texture*
    texture(render::TextureHandle handle) const noexcept;
    [[nodiscard]] const render::CubemapTexture*
    cubemap(render::CubemapHandle handle) const noexcept;
    [[nodiscard]] render::MaterialGpuData*
    material(render::MaterialHandle handle) noexcept;
    [[nodiscard]] const render::MaterialGpuData*
    material(render::MaterialHandle handle) const noexcept;
    [[nodiscard]] render::MaterialDesc*
    material_desc(render::MaterialHandle handle) noexcept;
    [[nodiscard]] const render::MaterialDesc*
    material_desc(render::MaterialHandle handle) const noexcept;
    [[nodiscard]] scene::Scene* scene(render::SceneHandle handle) noexcept;
    [[nodiscard]] const scene::Scene*
    scene(render::SceneHandle handle) const noexcept;

    [[nodiscard]] bool is_alive(render::MeshHandle handle) const noexcept;
    [[nodiscard]] bool is_alive(render::TextureHandle handle) const noexcept;
    [[nodiscard]] bool is_alive(render::MaterialHandle handle) const noexcept;
    [[nodiscard]] bool is_alive(render::SceneHandle handle) const noexcept;
    [[nodiscard]] bool is_alive(AssetBundleHandle handle) const noexcept;

    [[nodiscard]] AssetDebugSnapshot debug_snapshot() const;
    [[nodiscard]] std::vector<render::MaterialHandle>
    live_material_handles() const;
    [[nodiscard]] std::size_t live_asset_count() const noexcept;
    [[nodiscard]] std::size_t live_pipeline_count() const noexcept;

  private:
    [[nodiscard]] GltfSceneAssets
    upload_scene_assets(const ImportedScene& imported,
                        const std::filesystem::path& path,
                        SceneAssetImport* authored);

    struct AssetBundle {
        render::SceneHandle scene{};
        std::vector<render::MeshHandle> meshes{};
        std::vector<render::MaterialHandle> materials{};
        std::vector<render::TextureHandle> textures{};
    };

    template <typename Resource> struct Slot {
        Resource resource{};
        AssetDebugRecord debug{};
    };

    template <typename Handle, typename Resource>
    [[nodiscard]] Handle insert(std::vector<Slot<Resource>>& slots,
                                Resource resource,
                                AssetDebugRecord debug);

    template <typename Handle, typename Resource>
    [[nodiscard]] Resource* resolve(std::vector<Slot<Resource>>& slots,
                                    Handle handle) noexcept;

    template <typename Handle, typename Resource>
    [[nodiscard]] const Resource*
    resolve(const std::vector<Slot<Resource>>& slots,
            Handle handle) const noexcept;

    template <typename Handle, typename Resource>
    void destroy_slot(std::vector<Slot<Resource>>& slots,
                      Handle handle) noexcept;

    [[nodiscard]] AssetDebugRecord
    make_debug_record(AssetKind kind,
                      std::string_view name,
                      std::filesystem::path source_path,
                      std::uint32_t generation,
                      bool alive = true) const;

    const vk::Device* device_{nullptr};
    const vk::Allocator* allocator_{nullptr};
    std::vector<Slot<render::Mesh>> meshes_{};
    std::vector<Slot<render::Texture>> textures_{};
    std::vector<Slot<render::CubemapTexture>> cubemaps_{};
    std::vector<Slot<render::MaterialDesc>> materials_{};
    std::vector<Slot<scene::Scene>> scenes_{};
    std::vector<Slot<AssetBundle>> bundles_{};
    std::vector<Slot<std::monostate>> pipelines_{};
    std::vector<Slot<std::monostate>> images_{};
};

} // namespace lg::assets
