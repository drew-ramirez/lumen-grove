#include "assets/GltfLoader.hpp"

#include "render/TangentBuilder.hpp"

#include <fastgltf/core.hpp>
#include <fastgltf/glm_element_traits.hpp>
#include <fastgltf/tools.hpp>
#include <fastgltf/types.hpp>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include <glm/ext/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

namespace lg::assets {
namespace {

[[nodiscard]] std::string load_error_message(const std::filesystem::path& path,
                                             fastgltf::Error error)
{
    std::string message = "Failed to load glTF '" + path.string() +
                          "': " + std::string{fastgltf::getErrorName(error)} +
                          " (" + std::string{fastgltf::getErrorMessage(error)} +
                          ")";
    if (error == fastgltf::Error::MissingExtensions ||
        error == fastgltf::Error::UnknownRequiredExtension) {
        message += ". The asset requires an unsupported glTF extension.";
    }
    return message;
}

[[nodiscard]] glm::vec3 to_glm(const fastgltf::math::fvec3& value)
{
    return glm::vec3{value.x(), value.y(), value.z()};
}

template <typename String>
[[nodiscard]] std::string to_std_string(const String& value)
{
    return std::string{value.begin(), value.end()};
}

[[nodiscard]] glm::vec4 to_glm(const fastgltf::math::fvec4& value)
{
    return glm::vec4{value.x(), value.y(), value.z(), value.w()};
}

[[nodiscard]] glm::mat4 to_glm(const fastgltf::math::fmat4x4& value)
{
    glm::mat4 result{1.0F};
    for (std::size_t column = 0; column < 4U; ++column) {
        for (std::size_t row = 0; row < 4U; ++row) {
            result[static_cast<int>(column)][static_cast<int>(row)] =
                value[column][row];
        }
    }
    return result;
}

[[nodiscard]] glm::mat4 to_glm(const fastgltf::TRS& transform)
{
    const auto translation =
        glm::translate(glm::mat4{1.0F}, to_glm(transform.translation));
    const glm::quat rotation{transform.rotation.w(),
                             transform.rotation.x(),
                             transform.rotation.y(),
                             transform.rotation.z()};
    const auto scale = glm::scale(glm::mat4{1.0F}, to_glm(transform.scale));
    return translation * glm::mat4_cast(rotation) * scale;
}

[[nodiscard]] glm::mat4 to_glm_transform(const fastgltf::Node& node)
{
    return std::visit(
        [](const auto& transform) -> glm::mat4 { return to_glm(transform); },
        node.transform);
}

[[nodiscard]] TextureWrap to_wrap(fastgltf::Wrap wrap)
{
    switch (wrap) {
    case fastgltf::Wrap::ClampToEdge:
        return TextureWrap::clamp_to_edge;
    case fastgltf::Wrap::MirroredRepeat:
        return TextureWrap::mirrored_repeat;
    case fastgltf::Wrap::Repeat:
        return TextureWrap::repeat;
    }
    return TextureWrap::repeat;
}

[[nodiscard]] AlphaMode to_alpha_mode(fastgltf::AlphaMode mode)
{
    switch (mode) {
    case fastgltf::AlphaMode::Opaque:
        return AlphaMode::opaque;
    case fastgltf::AlphaMode::Mask:
        return AlphaMode::mask;
    case fastgltf::AlphaMode::Blend:
        return AlphaMode::blend;
    }
    return AlphaMode::opaque;
}

[[nodiscard]] std::string_view
texture_semantic_name(TextureSemantic semantic) noexcept
{
    switch (semantic) {
    case TextureSemantic::base_color_srgb:
        return "base color";
    case TextureSemantic::metallic_roughness_linear:
        return "metallic roughness";
    case TextureSemantic::normal_linear:
        return "normal";
    case TextureSemantic::occlusion_linear:
        return "occlusion";
    case TextureSemantic::emissive_srgb:
        return "emissive";
    }
    return "unknown";
}

[[nodiscard]] ImportedSampler sampler_for_texture(const fastgltf::Asset& asset,
                                                  std::size_t texture_index)
{
    const auto& texture = asset.textures.at(texture_index);
    if (!texture.samplerIndex) {
        return ImportedSampler{};
    }

    const auto& sampler = asset.samplers.at(*texture.samplerIndex);
    return ImportedSampler{
        .wrap_s = to_wrap(sampler.wrapS),
        .wrap_t = to_wrap(sampler.wrapT),
    };
}

void warn_unsupported_image_source(ImportedScene& scene,
                                   std::size_t texture_index,
                                   TextureSemantic semantic,
                                   std::string_view source_kind)
{
    scene.warnings.push_back(
        "glTF " + std::string{texture_semantic_name(semantic)} + " texture " +
        std::to_string(texture_index) + " uses unsupported " +
        std::string{source_kind} + " image data; no source path was imported.");
}

[[nodiscard]] std::filesystem::path
resolve_texture_source_path(ImportedScene& scene,
                            const fastgltf::Asset& asset,
                            const std::filesystem::path& gltf_parent_dir,
                            std::size_t texture_index,
                            TextureSemantic semantic)
{
    const auto& texture = asset.textures.at(texture_index);
    if (!texture.imageIndex) {
        scene.warnings.push_back(
            "glTF " + std::string{texture_semantic_name(semantic)} +
            " texture " + std::to_string(texture_index) +
            " does not reference a core image; no source path was imported.");
        return {};
    }

    const auto& image = asset.images.at(*texture.imageIndex);
    if (const auto* uri_source =
            std::get_if<fastgltf::sources::URI>(&image.data)) {
        if (uri_source->uri.isLocalPath()) {
            return (gltf_parent_dir / uri_source->uri.fspath())
                .lexically_normal();
        }
        warn_unsupported_image_source(
            scene, texture_index, semantic, "non-local URI");
        return {};
    }
    if (std::holds_alternative<fastgltf::sources::BufferView>(image.data)) {
        warn_unsupported_image_source(
            scene, texture_index, semantic, "buffer-view");
        return {};
    }

    warn_unsupported_image_source(scene, texture_index, semantic, "embedded");
    return {};
}

[[nodiscard]] std::uint32_t
add_texture(ImportedScene& scene,
            const fastgltf::Asset& asset,
            const std::filesystem::path& gltf_parent_dir,
            std::size_t texture_index,
            TextureSemantic semantic)
{
    scene.textures.push_back(ImportedTexture{
        .source_path = resolve_texture_source_path(
            scene, asset, gltf_parent_dir, texture_index, semantic),
        .semantic = semantic,
        .sampler = sampler_for_texture(asset, texture_index),
    });
    return static_cast<std::uint32_t>(scene.textures.size() - 1U);
}

void import_texture_slot(std::optional<std::uint32_t>& slot,
                         ImportedScene& scene,
                         const fastgltf::Asset& asset,
                         const std::filesystem::path& gltf_parent_dir,
                         const fastgltf::Optional<fastgltf::TextureInfo>& info,
                         TextureSemantic semantic)
{
    if (info) {
        slot = add_texture(
            scene, asset, gltf_parent_dir, info->textureIndex, semantic);
    }
}

void import_texture_slot(
    std::optional<std::uint32_t>& slot,
    ImportedScene& scene,
    const fastgltf::Asset& asset,
    const std::filesystem::path& gltf_parent_dir,
    const fastgltf::Optional<fastgltf::NormalTextureInfo>& info,
    TextureSemantic semantic)
{
    if (info) {
        slot = add_texture(
            scene, asset, gltf_parent_dir, info->textureIndex, semantic);
    }
}

void import_texture_slot(
    std::optional<std::uint32_t>& slot,
    ImportedScene& scene,
    const fastgltf::Asset& asset,
    const std::filesystem::path& gltf_parent_dir,
    const fastgltf::Optional<fastgltf::OcclusionTextureInfo>& info,
    TextureSemantic semantic)
{
    if (info) {
        slot = add_texture(
            scene, asset, gltf_parent_dir, info->textureIndex, semantic);
    }
}

[[nodiscard]] ImportedMaterial
import_material(ImportedScene& scene,
                const fastgltf::Asset& asset,
                const std::filesystem::path& gltf_parent_dir,
                const fastgltf::Material& source)
{
    ImportedMaterial material{
        .name = to_std_string(source.name),
        .base_color_factor = to_glm(source.pbrData.baseColorFactor),
        .metallic_factor = source.pbrData.metallicFactor,
        .roughness_factor = source.pbrData.roughnessFactor,
        .emissive_factor = to_glm(source.emissiveFactor),
        .alpha_cutoff = source.alphaCutoff,
        .alpha_mode = to_alpha_mode(source.alphaMode),
        .double_sided = source.doubleSided,
    };
    import_texture_slot(material.base_color_texture,
                        scene,
                        asset,
                        gltf_parent_dir,
                        source.pbrData.baseColorTexture,
                        TextureSemantic::base_color_srgb);
    import_texture_slot(material.metallic_roughness_texture,
                        scene,
                        asset,
                        gltf_parent_dir,
                        source.pbrData.metallicRoughnessTexture,
                        TextureSemantic::metallic_roughness_linear);
    import_texture_slot(material.normal_texture,
                        scene,
                        asset,
                        gltf_parent_dir,
                        source.normalTexture,
                        TextureSemantic::normal_linear);
    import_texture_slot(material.occlusion_texture,
                        scene,
                        asset,
                        gltf_parent_dir,
                        source.occlusionTexture,
                        TextureSemantic::occlusion_linear);
    import_texture_slot(material.emissive_texture,
                        scene,
                        asset,
                        gltf_parent_dir,
                        source.emissiveTexture,
                        TextureSemantic::emissive_srgb);
    return material;
}

template <typename T>
[[nodiscard]] std::vector<T> read_accessor(const fastgltf::Asset& asset,
                                           std::size_t accessor_index)
{
    const auto& accessor = asset.accessors.at(accessor_index);
    std::vector<T> values(accessor.count);
    std::size_t index = 0;
    fastgltf::iterateAccessor<T>(
        asset, accessor, [&values, &index](const T& value) {
            values.at(index++) = value;
        });
    return values;
}

[[nodiscard]] ImportedPrimitive
import_primitive(const fastgltf::Asset& asset,
                 const fastgltf::Mesh& mesh,
                 const fastgltf::Primitive& primitive,
                 std::uint32_t primitive_index)
{
    if (primitive.type != fastgltf::PrimitiveType::Triangles) {
        throw std::runtime_error(
            "glTF primitive uses a non-triangle topology.");
    }

    const auto position_attribute = primitive.findAttribute("POSITION");
    if (position_attribute == primitive.attributes.end()) {
        throw std::runtime_error("glTF primitive is missing POSITION data.");
    }

    const auto positions =
        read_accessor<glm::vec3>(asset, position_attribute->accessorIndex);
    const auto normal_attribute = primitive.findAttribute("NORMAL");
    const auto uv_attribute = primitive.findAttribute("TEXCOORD_0");
    const auto tangent_attribute = primitive.findAttribute("TANGENT");
    const std::vector<glm::vec3> normals =
        normal_attribute == primitive.attributes.end()
            ? std::vector<glm::vec3>(positions.size(), {0.0F, 1.0F, 0.0F})
            : read_accessor<glm::vec3>(asset, normal_attribute->accessorIndex);
    const std::vector<glm::vec2> uvs =
        uv_attribute == primitive.attributes.end()
            ? std::vector<glm::vec2>(positions.size(), {0.0F, 0.0F})
            : read_accessor<glm::vec2>(asset, uv_attribute->accessorIndex);
    const std::vector<glm::vec4> tangents =
        tangent_attribute == primitive.attributes.end()
            ? std::vector<glm::vec4>(positions.size(), {1.0F, 0.0F, 0.0F, 1.0F})
            : read_accessor<glm::vec4>(asset, tangent_attribute->accessorIndex);

    render::MeshData mesh_data{};
    mesh_data.vertices.reserve(positions.size());
    for (std::size_t index = 0; index < positions.size(); ++index) {
        const glm::vec3 normal = index < normals.size()
                                     ? normals[index]
                                     : glm::vec3{0.0F, 1.0F, 0.0F};
        mesh_data.vertices.push_back(render::Vertex{
            .position = positions[index],
            .color = {1.0F, 1.0F, 1.0F},
            .normal = normal,
            .uv = index < uvs.size() ? uvs[index] : glm::vec2{0.0F, 0.0F},
            .tangent = index < tangents.size()
                           ? tangents[index]
                           : glm::vec4{1.0F, 0.0F, 0.0F, 1.0F},
        });
    }

    if (primitive.indicesAccessor) {
        mesh_data.indices =
            read_accessor<std::uint32_t>(asset, *primitive.indicesAccessor);
    } else {
        mesh_data.indices.reserve(mesh_data.vertices.size());
        for (std::size_t index = 0; index < mesh_data.vertices.size();
             ++index) {
            mesh_data.indices.push_back(static_cast<std::uint32_t>(index));
        }
    }

    if (tangent_attribute == primitive.attributes.end()) {
        render::generate_tangents(mesh_data);
    }

    return ImportedPrimitive{
        .name = mesh.name.empty()
                    ? "primitive_" + std::to_string(primitive_index)
                    : to_std_string(mesh.name) + "_" +
                          std::to_string(primitive_index),
        .mesh = std::move(mesh_data),
        .material_index =
            primitive.materialIndex
                ? static_cast<std::uint32_t>(*primitive.materialIndex)
                : 0U,
    };
}

void append_mesh_primitives(ImportedScene& scene,
                            const fastgltf::Asset& asset,
                            std::size_t mesh_index,
                            ImportedNode& node)
{
    const auto& mesh = asset.meshes.at(mesh_index);
    for (const auto& primitive : mesh.primitives) {
        const auto primitive_index =
            static_cast<std::uint32_t>(scene.primitives.size());
        scene.primitives.push_back(
            import_primitive(asset, mesh, primitive, primitive_index));
        node.primitive_indices.push_back(primitive_index);
    }
}

void import_node_tree(ImportedScene& scene,
                      const fastgltf::Asset& asset,
                      std::size_t node_index,
                      const glm::mat4& parent_from_world)
{
    const auto& source = asset.nodes.at(node_index);
    ImportedNode node{
        .name = to_std_string(source.name),
        .local_from_parent = to_glm_transform(source),
    };
    node.world_from_node = parent_from_world * node.local_from_parent;

    if (source.meshIndex) {
        append_mesh_primitives(scene, asset, *source.meshIndex, node);
    }
    for (const auto child : source.children) {
        node.children.push_back(static_cast<std::uint32_t>(child));
    }

    if (node_index >= scene.nodes.size()) {
        scene.nodes.resize(node_index + 1U);
    }
    scene.nodes[node_index] = std::move(node);

    for (const auto child : source.children) {
        import_node_tree(
            scene, asset, child, scene.nodes.at(node_index).world_from_node);
    }
}

} // namespace

ImportedScene load_gltf_scene(const std::filesystem::path& path)
{
    auto data = fastgltf::GltfDataBuffer::FromPath(path);
    if (const auto error = data.error(); error != fastgltf::Error::None) {
        throw std::runtime_error(load_error_message(path, error));
    }

    fastgltf::Parser parser{};
    constexpr auto options = fastgltf::Options::LoadExternalBuffers |
                             fastgltf::Options::GenerateMeshIndices;
    auto asset = parser.loadGltf(data.get(), path.parent_path(), options);
    if (const auto error = asset.error(); error != fastgltf::Error::None) {
        throw std::runtime_error(load_error_message(path, error));
    }

    ImportedScene scene{};
    const auto gltf_parent_dir = path.parent_path();
    scene.materials.reserve(asset->materials.size());
    for (const auto& material : asset->materials) {
        scene.materials.push_back(
            import_material(scene, asset.get(), gltf_parent_dir, material));
    }
    if (scene.materials.empty()) {
        scene.materials.push_back(ImportedMaterial{});
    }

    const auto scene_index = asset->defaultScene.value_or(0U);
    if (scene_index >= asset->scenes.size()) {
        throw std::runtime_error("glTF default scene index is out of range.");
    }

    const auto& source_scene = asset->scenes.at(scene_index);
    for (const auto node_index : source_scene.nodeIndices) {
        scene.root_nodes.push_back(static_cast<std::uint32_t>(node_index));
        import_node_tree(scene, asset.get(), node_index, glm::mat4{1.0F});
    }

    if (scene.primitives.empty()) {
        throw std::runtime_error("glTF scene contains no mesh primitives.");
    }
    return scene;
}

render::MeshData merge_gltf_primitives(const ImportedScene& scene)
{
    render::MeshData merged{};
    for (const auto& primitive : scene.primitives) {
        const auto base_vertex =
            static_cast<std::uint32_t>(merged.vertices.size());
        merged.vertices.insert(merged.vertices.end(),
                               primitive.mesh.vertices.begin(),
                               primitive.mesh.vertices.end());
        merged.indices.reserve(merged.indices.size() +
                               primitive.mesh.indices.size());
        for (const auto index : primitive.mesh.indices) {
            merged.indices.push_back(base_vertex + index);
        }
    }
    return merged;
}

render::MaterialGpuData material_gpu_data(const ImportedMaterial& material)
{
    render::MaterialGpuData gpu{};
    const auto alpha_mode = material.alpha_mode == AlphaMode::mask
                                ? render::MaterialAlphaMode::mask
                            : material.alpha_mode == AlphaMode::blend
                                ? render::MaterialAlphaMode::blend
                                : render::MaterialAlphaMode::opaque;
    gpu.base_color = material.base_color_factor;
    gpu.pbr_factors.x = std::clamp(material.metallic_factor, 0.0F, 1.0F);
    gpu.pbr_factors.y = std::clamp(material.roughness_factor, 0.04F, 1.0F);
    gpu.pbr_factors.z = 1.0F;
    gpu.pbr_factors.w = static_cast<float>(render::MaterialDebugMode::lit);
    gpu.emissive = glm::vec4{material.emissive_factor, 0.0F};
    gpu.material_controls = {
        static_cast<float>(alpha_mode),
        material.alpha_cutoff,
        1.0F,
        material.double_sided ? 1.0F : 0.0F,
    };
    return gpu;
}

} // namespace lg::assets
