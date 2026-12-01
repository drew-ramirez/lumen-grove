#include "assets/AssetManager.hpp"

#include "assets/AssetPaths.hpp"
#include "assets/DdsLoader.hpp"
#include "assets/GltfLoader.hpp"
#include "assets/ImageLoader.hpp"
#include "assets/ObjLoader.hpp"
#include "assets/SceneAssetLoader.hpp"
#include "core/PathText.hpp"
#include "render/Bounds.hpp"
#include "render/Lighting.hpp"
#include "vk/DeletionQueue.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <iomanip>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <tuple>
#include <utility>

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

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
    const auto input = path_utf8(path) + "#" + std::to_string(size) + "#" +
                       std::to_string(stamp_count);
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

[[nodiscard]] render::TextureColorSpace
texture_color_space(TextureSemantic semantic) noexcept
{
    switch (semantic) {
    case TextureSemantic::base_color_srgb:
    case TextureSemantic::emissive_srgb:
        return render::TextureColorSpace::srgb;
    case TextureSemantic::metallic_roughness_linear:
    case TextureSemantic::normal_linear:
    case TextureSemantic::occlusion_linear:
        return render::TextureColorSpace::linear;
    }
    return render::TextureColorSpace::srgb;
}

[[nodiscard]] render::TextureWrapMode texture_wrap(TextureWrap wrap) noexcept
{
    switch (wrap) {
    case TextureWrap::repeat:
        return render::TextureWrapMode::repeat;
    case TextureWrap::clamp_to_edge:
        return render::TextureWrapMode::clamp_to_edge;
    case TextureWrap::mirrored_repeat:
        return render::TextureWrapMode::mirrored_repeat;
    }
    return render::TextureWrapMode::repeat;
}

[[nodiscard]] render::TextureSamplerDesc
texture_sampler_desc(ImportedSampler sampler) noexcept
{
    const auto filter = [](TextureFilter value) {
        return value == TextureFilter::nearest ? render::TextureFilter::nearest
                                               : render::TextureFilter::linear;
    };
    render::TextureMipFilter mip_filter{};
    switch (sampler.mip_filter) {
    case TextureMipFilter::none:
        mip_filter = render::TextureMipFilter::disabled;
        break;
    case TextureMipFilter::nearest:
        mip_filter = render::TextureMipFilter::nearest;
        break;
    case TextureMipFilter::linear:
        mip_filter = render::TextureMipFilter::linear;
        break;
    }
    return render::TextureSamplerDesc{
        .wrap_u = texture_wrap(sampler.wrap_s),
        .wrap_v = texture_wrap(sampler.wrap_t),
        .wrap_w = render::TextureWrapMode::repeat,
        .min_filter = filter(sampler.min_filter),
        .mag_filter = filter(sampler.mag_filter),
        .mip_filter = mip_filter,
    };
}

struct ResolvedTextureSource {
    std::filesystem::path path{};
    bool dds{false};
};

[[nodiscard]] ResolvedTextureSource
resolve_texture_source(const std::filesystem::path& source_path)
{
    if (source_path.empty()) {
        return {};
    }
    if (std::filesystem::is_regular_file(source_path)) {
        return ResolvedTextureSource{
            .path = source_path,
            .dds = is_dds_image_path(source_path),
        };
    }

    const auto dds_path = dds_sidecar_path(source_path);
    if (dds_path != source_path && std::filesystem::is_regular_file(dds_path)) {
        return ResolvedTextureSource{.path = dds_path, .dds = true};
    }
    return ResolvedTextureSource{.path = source_path, .dds = false};
}

[[nodiscard]] render::MaterialAlphaMode
material_alpha_mode(AlphaMode alpha_mode) noexcept
{
    switch (alpha_mode) {
    case AlphaMode::opaque:
        return render::MaterialAlphaMode::opaque;
    case AlphaMode::mask:
        return render::MaterialAlphaMode::mask;
    case AlphaMode::blend:
        return render::MaterialAlphaMode::blend;
    }
    return render::MaterialAlphaMode::opaque;
}

[[nodiscard]] ImageData solid_rgba8_image(std::byte red,
                                          std::byte green,
                                          std::byte blue,
                                          std::byte alpha)
{
    return ImageData{
        .width = 1,
        .height = 1,
        .source_channels = 4,
        .channels = 4,
        .pixels = {red, green, blue, alpha},
    };
}

[[nodiscard]] render::SphereBounds mesh_bounds(const render::MeshData& mesh)
{
    if (mesh.vertices.empty()) {
        return {};
    }

    glm::vec3 minimum = mesh.vertices.front().position;
    glm::vec3 maximum = mesh.vertices.front().position;
    for (const auto& vertex : mesh.vertices) {
        minimum = glm::min(minimum, vertex.position);
        maximum = glm::max(maximum, vertex.position);
    }

    const auto center = (minimum + maximum) * 0.5F;
    float radius = 0.0F;
    for (const auto& vertex : mesh.vertices) {
        radius = std::max(radius, glm::length(vertex.position - center));
    }
    return render::SphereBounds{.center = center, .radius = radius};
}

[[nodiscard]] glm::vec4 pack_bounds(render::SphereBounds bounds) noexcept
{
    return glm::vec4{bounds.center, bounds.radius};
}

[[nodiscard]] render::SphereBounds combine_bounds(render::SphereBounds left,
                                                  render::SphereBounds right)
{
    const auto offset = right.center - left.center;
    const float distance = glm::length(offset);
    if (left.radius <= 0.0F) {
        return right;
    }
    if (right.radius <= 0.0F) {
        return left;
    }
    if (distance + right.radius <= left.radius) {
        return left;
    }
    if (distance + left.radius <= right.radius) {
        return right;
    }

    const float radius = (distance + left.radius + right.radius) * 0.5F;
    const auto direction =
        distance > 0.0001F ? offset / distance : glm::vec3{1.0F, 0.0F, 0.0F};
    const auto center = left.center + direction * (radius - left.radius);
    return render::SphereBounds{.center = center, .radius = radius};
}

[[nodiscard]] GltfScenePlan
plan_authored_scene(SceneAssetImport& authored,
                    std::span<const render::MeshHandle> meshes,
                    std::span<const render::MaterialHandle> materials)
{
    GltfScenePlan plan{.scene = std::move(authored.scene)};
    plan.warnings = authored.imported.warnings;
    std::vector<glm::vec4> local_bounds;
    local_bounds.reserve(authored.imported.primitives.size());
    for (const auto& primitive : authored.imported.primitives) {
        local_bounds.push_back(pack_bounds(mesh_bounds(primitive.mesh)));
    }
    for (const auto& binding : authored.bindings) {
        const auto& entity = *plan.scene.renderable(binding.entity);
        plan.scene.bind_render_assets(
            binding.entity,
            binding.primitive ? meshes[*binding.primitive] : entity.mesh,
            binding.material ? materials[*binding.material] : entity.material,
            binding.primitive ? local_bounds[*binding.primitive]
                              : entity.local_bounds_sphere);
    }
    const auto draws = plan.scene.build_draw_packets(
        [](render::MeshHandle) -> const render::Mesh* { return nullptr; }, 0.0);
    std::optional<render::SphereBounds> scene_bounds;
    for (const auto& draw : draws) {
        if (draw.mesh_handle) {
            ++plan.stats.primitive_count;
            const auto bounds = render::transform_bounds(
                render::sphere_from_vec4(draw.local_bounds_sphere), draw.model);
            scene_bounds =
                scene_bounds ? combine_bounds(*scene_bounds, bounds) : bounds;
        }
    }
    if (scene_bounds) {
        plan.stats.bounds_sphere = pack_bounds(*scene_bounds);
    }
    plan.stats.material_count = static_cast<std::uint32_t>(materials.size());
    plan.stats.texture_count =
        static_cast<std::uint32_t>(authored.imported.textures.size());
    return plan;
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
    case AssetKind::bundle:
        return "bundle";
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

GltfScenePlan
plan_gltf_render_scene(const ImportedScene& imported,
                       std::span<const render::MeshHandle> primitive_meshes,
                       std::span<const render::MaterialHandle> materials)
{
    if (primitive_meshes.size() < imported.primitives.size()) {
        throw std::runtime_error(
            "glTF scene plan has fewer mesh handles than primitives.");
    }
    if (materials.empty()) {
        throw std::runtime_error("glTF scene plan requires a material handle.");
    }

    GltfScenePlan plan{};
    plan.warnings = imported.warnings;
    plan.stats.primitive_count =
        static_cast<std::uint32_t>(imported.primitives.size());
    plan.stats.material_count = static_cast<std::uint32_t>(materials.size());
    plan.stats.texture_count =
        static_cast<std::uint32_t>(imported.textures.size());

    render::SphereBounds scene_bounds{};
    bool has_bounds = false;
    std::uint32_t sort_key = 0;
    for (std::uint32_t node_index = 0;
         node_index < static_cast<std::uint32_t>(imported.nodes.size());
         ++node_index) {
        const auto& node = imported.nodes[node_index];
        for (const auto primitive_index : node.primitive_indices) {
            if (primitive_index >= imported.primitives.size()) {
                plan.warnings.push_back(
                    "glTF node referenced an invalid primitive index.");
                continue;
            }

            const auto& primitive = imported.primitives[primitive_index];
            std::uint32_t material_index = primitive.material_index;
            if (material_index >= materials.size()) {
                material_index = 0;
                plan.warnings.push_back(
                    "glTF primitive referenced an invalid material index.");
            }

            const auto local_bounds = mesh_bounds(primitive.mesh);
            const auto world_bounds =
                render::transform_bounds(local_bounds, node.world_from_node);
            scene_bounds = has_bounds
                               ? combine_bounds(scene_bounds, world_bounds)
                               : world_bounds;
            has_bounds = true;

            const auto name = node.name.empty()
                                  ? primitive.name
                                  : node.name + "/" + primitive.name;
            plan.scene.add(scene::Renderable{
                .name = name,
                .mesh = primitive_meshes[primitive_index],
                .material = materials[material_index],
                .local_bounds_sphere = pack_bounds(local_bounds),
                .sort_key = sort_key++,
                .fixed_local_from_parent = node.world_from_node,
            });
        }
    }

    if (!has_bounds) {
        plan.warnings.push_back("glTF scene plan produced no renderables.");
    } else {
        plan.stats.bounds_sphere = pack_bounds(scene_bounds);
    }

    const auto center = glm::vec3{plan.stats.bounds_sphere};
    const float radius = std::max(plan.stats.bounds_sphere.w, 1.0F);
    plan.scene.add_directional_light(scene::DirectionalLight{
        .direction = {-0.35F, -0.85F, -0.45F},
        .intensity = 2.0F,
        .color = {1.0F, 0.96F, 0.86F},
    });
    plan.scene.add_point_light(scene::PointLight{
        .position = center + glm::vec3{-radius, radius * 0.45F, radius * 0.3F},
        .radius = radius * 3.0F,
        .color = {0.55F, 0.7F, 1.0F},
        .intensity = 2.2F,
    });
    plan.scene.add_point_light(scene::PointLight{
        .position = center + glm::vec3{radius, radius * 0.35F, -radius},
        .radius = radius * 2.6F,
        .color = {1.0F, 0.65F, 0.38F},
        .intensity = 1.8F,
    });

    return plan;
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
    std::filesystem::path metallic_roughness_texture_path{};
    std::filesystem::path normal_texture_path{};
    std::filesystem::path occlusion_texture_path{};
    std::filesystem::path emissive_texture_path{};
    if (!imported_gltf.materials.empty()) {
        const auto& first_material = imported_gltf.materials.front();
        material = material_gpu_data(first_material);
        base_color_texture_path = imported_texture_path(
            imported_gltf, first_material.base_color_texture);
        metallic_roughness_texture_path = imported_texture_path(
            imported_gltf, first_material.metallic_roughness_texture);
        normal_texture_path =
            imported_texture_path(imported_gltf, first_material.normal_texture);
        occlusion_texture_path = imported_texture_path(
            imported_gltf, first_material.occlusion_texture);
        emissive_texture_path = imported_texture_path(
            imported_gltf, first_material.emissive_texture);
    }
    if (base_color_texture_path.empty()) {
        base_color_texture_path = paths.fallback_base_color_texture;
    }
    if (normal_texture_path.empty()) {
        normal_texture_path = paths.fallback_normal_texture;
    }

    assets.base_color_texture =
        add_texture("Material Viewer Base Color Texture",
                    render::Texture{*allocator_,
                                    *device_,
                                    load_rgba8_image(base_color_texture_path),
                                    "Material Viewer Base Color Texture"},
                    base_color_texture_path);
    assets.metallic_roughness_texture =
        metallic_roughness_texture_path.empty()
            ? add_texture(
                  "Material Viewer Metallic Roughness Fallback",
                  render::Texture{*allocator_,
                                  *device_,
                                  solid_rgba8_image(std::byte{255},
                                                    std::byte{255},
                                                    std::byte{255},
                                                    std::byte{255}),
                                  "Material Viewer Metallic Roughness Fallback",
                                  render::TextureColorSpace::linear},
                  paths.gltf_model)
            : add_texture("Material Viewer Metallic Roughness Texture",
                          render::Texture{
                              *allocator_,
                              *device_,
                              load_rgba8_image(metallic_roughness_texture_path),
                              "Material Viewer Metallic Roughness Texture",
                              render::TextureColorSpace::linear},
                          metallic_roughness_texture_path);
    assets.normal_texture =
        add_texture("Material Viewer Normal Texture",
                    render::Texture{*allocator_,
                                    *device_,
                                    load_rgba8_image(normal_texture_path),
                                    "Material Viewer Normal Texture",
                                    render::TextureColorSpace::linear},
                    normal_texture_path);
    assets.occlusion_texture =
        occlusion_texture_path == metallic_roughness_texture_path
            ? assets.metallic_roughness_texture
        : occlusion_texture_path.empty()
            ? add_texture("Material Viewer Occlusion Fallback",
                          render::Texture{*allocator_,
                                          *device_,
                                          solid_rgba8_image(std::byte{255},
                                                            std::byte{255},
                                                            std::byte{255},
                                                            std::byte{255}),
                                          "Material Viewer Occlusion Fallback",
                                          render::TextureColorSpace::linear},
                          paths.gltf_model)
            : add_texture(
                  "Material Viewer Occlusion Texture",
                  render::Texture{*allocator_,
                                  *device_,
                                  load_rgba8_image(occlusion_texture_path),
                                  "Material Viewer Occlusion Texture",
                                  render::TextureColorSpace::linear},
                  occlusion_texture_path);
    assets.emissive_texture =
        emissive_texture_path.empty()
            ? add_texture("Material Viewer Emissive Fallback",
                          render::Texture{*allocator_,
                                          *device_,
                                          solid_rgba8_image(std::byte{0},
                                                            std::byte{0},
                                                            std::byte{0},
                                                            std::byte{255}),
                                          "Material Viewer Emissive Fallback"},
                          paths.gltf_model)
            : add_texture(
                  "Material Viewer Emissive Texture",
                  render::Texture{*allocator_,
                                  *device_,
                                  load_rgba8_image(emissive_texture_path),
                                  "Material Viewer Emissive Texture"},
                  emissive_texture_path);
    assets.brdf_lut_texture =
        add_texture("Generated BRDF LUT",
                    render::Texture{*allocator_,
                                    *device_,
                                    render::create_brdf_lut_image(),
                                    "Generated BRDF LUT",
                                    render::TextureColorSpace::linear});
    assets.material = add_material(
        "Material Viewer Material",
        render::MaterialDesc{
            .gpu_data = material,
            .textures =
                render::MaterialTextureHandles{
                    .base_color = assets.base_color_texture,
                    .metallic_roughness = assets.metallic_roughness_texture,
                    .normal = assets.normal_texture,
                    .occlusion = assets.occlusion_texture,
                    .emissive = assets.emissive_texture,
                },
        },
        paths.gltf_model);

    return assets;
}

GltfSceneAssets
AssetManager::load_gltf_scene_assets(const std::filesystem::path& path)
{
    return upload_gltf_scene_assets(load_gltf_scene(path), path);
}

GltfSceneAssets
AssetManager::load_scene_assets(const std::filesystem::path& scene_file,
                                const scene::SceneMeshHandles& builtins)
{
    auto authored = read_scene_asset_import(scene_file, builtins);
    return upload_scene_assets(authored.imported, scene_file, &authored);
}

GltfSceneAssets
AssetManager::upload_gltf_scene_assets(const ImportedScene& imported,
                                       const std::filesystem::path& path)
{
    return upload_scene_assets(imported, path, nullptr);
}

GltfSceneAssets
AssetManager::upload_scene_assets(const ImportedScene& imported,
                                  const std::filesystem::path& path,
                                  SceneAssetImport* authored)
{
    if (device_ == nullptr || allocator_ == nullptr) {
        throw std::runtime_error(
            "Cannot load scene assets without Vulkan resources.");
    }

    GltfSceneAssets assets{};
    std::vector<render::TextureHandle> owned_textures;
    assets.primitive_meshes.reserve(imported.primitives.size());
    assets.materials.reserve(
        std::max(std::size_t{1}, imported.materials.size()));
    assets.textures.reserve(imported.textures.size());
    owned_textures.reserve(imported.textures.size() + 4);

    const auto retain_texture = [&](std::string_view name,
                                    render::Texture texture,
                                    const std::filesystem::path& source_path) {
        const auto handle = add_texture(name, std::move(texture), source_path);
        owned_textures.push_back(handle);
        return handle;
    };

    try {
        for (const auto& primitive : imported.primitives) {
            const auto name = primitive.name.empty()
                                  ? std::string{"glTF primitive"}
                                  : primitive.name;
            const auto& source =
                authored
                    ? authored->mesh_sources.at(assets.primitive_meshes.size())
                    : path;
            assets.primitive_meshes.push_back(
                add_mesh(name,
                         render::create_mesh_from_data(
                             *allocator_, *device_, primitive.mesh, name),
                         source));
        }

        const auto make_fallback = [&](std::string_view name,
                                       std::byte red,
                                       std::byte green,
                                       std::byte blue,
                                       render::TextureColorSpace space) {
            if (authored && imported.materials.empty()) {
                return render::TextureHandle{};
            }
            return retain_texture(
                name,
                render::Texture{
                    *allocator_,
                    *device_,
                    solid_rgba8_image(red, green, blue, std::byte{255}),
                    name,
                    space},
                {});
        };
        using enum render::TextureColorSpace;
        constexpr auto white = std::byte{255};
        const auto fallback_base_color =
            make_fallback("glTF White Base Color", white, white, white, srgb);
        const auto fallback_linear = make_fallback(
            "glTF White Data Texture", white, white, white, linear);
        const auto fallback_normal = make_fallback(
            "glTF Flat Normal", std::byte{128}, std::byte{128}, white, linear);
        const auto fallback_emissive = make_fallback("glTF Black Emissive",
                                                     std::byte{0},
                                                     std::byte{0},
                                                     std::byte{0},
                                                     srgb);

        using ImageKey = std::tuple<std::filesystem::path,
                                    std::optional<std::uint32_t>,
                                    render::TextureColorSpace>;
        struct SampledImage {
            render::TextureSamplerDesc sampler;
            render::TextureHandle texture;
        };
        std::map<ImageKey, std::vector<SampledImage>> texture_cache;
        const auto load_texture = [&](std::optional<std::uint32_t>
                                          texture_index,
                                      render::TextureHandle fallback) {
            if (!texture_index || *texture_index >= imported.textures.size()) {
                return fallback;
            }

            const auto& texture = imported.textures[*texture_index];
            const auto source = resolve_texture_source(texture.source_path);
            if (!texture.embedded_image &&
                !std::filesystem::is_regular_file(source.path)) {
                if (authored) {
                    throw std::runtime_error("Scene texture file is missing: " +
                                             path_utf8(texture.source_path));
                }
                if (!texture.source_path.empty()) {
                    assets.warnings.push_back("glTF texture path is missing: " +
                                              path_utf8(texture.source_path));
                }
                return fallback;
            }
            const auto color_space = texture_color_space(texture.semantic);
            const auto sampler = texture_sampler_desc(texture.sampler);
            const auto resolved_path =
                source.path.empty() ? source.path
                                    : std::filesystem::canonical(source.path);
            auto& views = texture_cache[ImageKey{
                resolved_path, texture.embedded_image, color_space}];
            const auto matching_view =
                std::ranges::find(views, sampler, &SampledImage::sampler);
            if (matching_view != views.end()) {
                return matching_view->texture;
            }

            const auto name =
                texture.embedded_image
                    ? "glTF Embedded Image " +
                          std::to_string(*texture.embedded_image)
                    : "glTF Texture " + path_utf8(source.path.filename());
            render::Texture view;
            if (!views.empty()) {
                view =
                    this->texture(views.front().texture)->with_sampler(sampler);
            } else if (texture.embedded_image) {
                view = render::Texture{
                    *allocator_,
                    *device_,
                    imported.embedded_images.at(*texture.embedded_image),
                    name,
                    color_space,
                    sampler};
            } else if (source.dds) {
                view = render::Texture{*allocator_,
                                       *device_,
                                       load_dds_image(source.path),
                                       name,
                                       color_space,
                                       sampler};
            } else {
                view = render::Texture{*allocator_,
                                       *device_,
                                       load_rgba8_image(source.path),
                                       name,
                                       color_space,
                                       sampler};
            }
            const auto handle =
                retain_texture(name,
                               std::move(view),
                               texture.embedded_image ? path : source.path);
            views.push_back({sampler, handle});
            assets.textures.push_back(handle);
            return handle;
        };

        for (const auto& material : imported.materials) {
            render::MaterialDesc desc{
                .gpu_data = material_gpu_data(material),
                .textures =
                    render::MaterialTextureHandles{
                        .base_color = load_texture(material.base_color_texture,
                                                   fallback_base_color),
                        .metallic_roughness =
                            load_texture(material.metallic_roughness_texture,
                                         fallback_linear),
                        .normal = load_texture(material.normal_texture,
                                               fallback_normal),
                        .occlusion = load_texture(material.occlusion_texture,
                                                  fallback_linear),
                        .emissive = load_texture(material.emissive_texture,
                                                 material.emissive_factor ==
                                                         glm::vec3{0.0F}
                                                     ? fallback_emissive
                                                     : fallback_base_color),
                    },
                .alpha_mode = material_alpha_mode(material.alpha_mode),
                .alpha_cutoff = material.alpha_cutoff,
                .double_sided = material.double_sided,
            };
            const auto name = material.name.empty()
                                  ? std::string{"glTF Material"}
                                  : material.name;
            assets.materials.push_back(
                add_material(name, std::move(desc), path));
        }
        if (assets.materials.empty() && !authored) {
            assets.materials.push_back(
                add_material("glTF Default Material",
                             render::MaterialDesc{
                                 .gpu_data = render::MaterialGpuData{},
                                 .textures =
                                     render::MaterialTextureHandles{
                                         .base_color = fallback_base_color,
                                         .metallic_roughness = fallback_linear,
                                         .normal = fallback_normal,
                                         .occlusion = fallback_linear,
                                         .emissive = fallback_emissive,
                                     },
                             },
                             path));
        }

        auto plan =
            authored ? plan_authored_scene(
                           *authored, assets.primitive_meshes, assets.materials)
                     : plan_gltf_render_scene(
                           imported, assets.primitive_meshes, assets.materials);
        assets.stats = plan.stats;
        assets.warnings.insert(
            assets.warnings.end(), plan.warnings.begin(), plan.warnings.end());
        const auto scene_name =
            authored ? plan.scene.metadata().name : std::string{"glTF Scene"};
        assets.scene =
            add_scene(scene_name.empty() ? path_utf8(path.stem()) : scene_name,
                      std::move(plan.scene),
                      path);
        assets.bundle = insert<AssetBundleHandle>(
            bundles_,
            AssetBundle{assets.scene,
                        assets.primitive_meshes,
                        assets.materials,
                        owned_textures},
            make_debug_record(AssetKind::bundle,
                              authored ? "Scene Asset Bundle"
                                       : "glTF Asset Bundle",
                              path,
                              1U));
    } catch (...) {
        destroy(assets.scene);
        for (const auto handle : assets.materials) {
            destroy(handle);
        }
        for (const auto handle : owned_textures) {
            destroy(handle);
        }
        for (const auto handle : assets.primitive_meshes) {
            destroy(handle);
        }
        throw;
    }
    return assets;
}

bool AssetManager::unload_bundle(AssetBundleHandle handle,
                                 vk::DeferredDeletionQueue& deletions,
                                 std::uint64_t last_submission)
{
    const auto* bundle = resolve(bundles_, handle);
    if (bundle == nullptr) {
        return false;
    }

    struct RetiredResources {
        std::vector<render::Mesh> meshes;
        std::vector<render::Texture> textures;
    };
    std::shared_ptr<RetiredResources> retired;
    if (last_submission != 0) {
        retired = std::make_shared<RetiredResources>();
        retired->meshes.reserve(bundle->meshes.size());
        retired->textures.reserve(bundle->textures.size());
        deletions.retire(last_submission, [resources = retired]() mutable {
            resources.reset();
        });
    }

    destroy(bundle->scene);
    for (const auto material : bundle->materials) {
        destroy(material);
    }
    for (const auto texture : bundle->textures) {
        if (retired) {
            if (auto* resource = resolve(textures_, texture)) {
                retired->textures.push_back(std::move(*resource));
            }
        }
        destroy(texture);
    }
    for (const auto mesh : bundle->meshes) {
        if (retired) {
            if (auto* resource = resolve(meshes_, mesh)) {
                retired->meshes.push_back(std::move(*resource));
            }
        }
        destroy(mesh);
    }
    destroy_slot(bundles_, handle);
    return true;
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
    return add_material(name,
                        render::MaterialDesc{.gpu_data = material},
                        std::move(source_path));
}

render::MaterialHandle
AssetManager::add_material(std::string_view name,
                           render::MaterialDesc material,
                           std::filesystem::path source_path)
{
    return insert<render::MaterialHandle>(
        materials_,
        std::move(material),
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
    auto* material = material_desc(handle);
    return material == nullptr ? nullptr : &material->gpu_data;
}

const render::MaterialGpuData*
AssetManager::material(render::MaterialHandle handle) const noexcept
{
    const auto* material = material_desc(handle);
    return material == nullptr ? nullptr : &material->gpu_data;
}

render::MaterialDesc*
AssetManager::material_desc(render::MaterialHandle handle) noexcept
{
    return resolve(materials_, handle);
}

const render::MaterialDesc*
AssetManager::material_desc(render::MaterialHandle handle) const noexcept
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

bool AssetManager::is_alive(AssetBundleHandle handle) const noexcept
{
    return resolve(bundles_, handle) != nullptr;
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
    append(bundles_);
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

std::vector<render::MaterialHandle> AssetManager::live_material_handles() const
{
    std::vector<render::MaterialHandle> handles{};
    handles.reserve(materials_.size());
    for (std::size_t index = 0; index < materials_.size(); ++index) {
        const auto& slot = materials_[index];
        if (slot.debug.alive) {
            handles.push_back(render::MaterialHandle{
                static_cast<std::uint32_t>(index), slot.debug.generation});
        }
    }
    return handles;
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
           count_alive(images_) + count_alive(bundles_);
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
