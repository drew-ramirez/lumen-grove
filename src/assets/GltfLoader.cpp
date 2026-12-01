#include "assets/GltfLoader.hpp"

#include "core/PathText.hpp"
#include "render/TangentBuilder.hpp"

#include <fastgltf/core.hpp>
#include <fastgltf/glm_element_traits.hpp>
#include <fastgltf/tools.hpp>
#include <fastgltf/types.hpp>
#include <meshoptimizer.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>

namespace lg::assets {
namespace {

[[nodiscard]] std::string load_error_message(const std::filesystem::path& path,
                                             fastgltf::Error error)
{
    std::string message = "Failed to load glTF '" + path_utf8(path) +
                          "': " + std::string{fastgltf::getErrorName(error)} +
                          " (" + std::string{fastgltf::getErrorMessage(error)} +
                          ")";
    if (error == fastgltf::Error::MissingExtensions ||
        error == fastgltf::Error::UnknownRequiredExtension) {
        message += ". The asset requires an unsupported glTF extension.";
    }
    return message;
}

[[nodiscard]] glm::vec3 to_glm(const fastgltf::math::nvec3& value)
{
    return glm::vec3{value.x(), value.y(), value.z()};
}

template <typename String>
[[nodiscard]] std::string to_std_string(const String& value)
{
    return std::string{value.begin(), value.end()};
}

[[nodiscard]] glm::vec4 to_glm(const fastgltf::math::nvec4& value)
{
    return glm::vec4{value.x(), value.y(), value.z(), value.w()};
}

[[nodiscard]] glm::mat4 to_glm(const fastgltf::math::nmat4x4& value)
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
    ImportedSampler imported{
        .wrap_s = to_wrap(sampler.wrapS),
        .wrap_t = to_wrap(sampler.wrapT),
        .mag_filter = sampler.magFilter == fastgltf::Filter::Nearest
                          ? TextureFilter::nearest
                          : TextureFilter::linear,
    };
    switch (sampler.minFilter.value_or(fastgltf::Filter::LinearMipMapLinear)) {
    case fastgltf::Filter::Nearest:
        imported.min_filter = TextureFilter::nearest;
        imported.mip_filter = TextureMipFilter::none;
        break;
    case fastgltf::Filter::Linear:
        imported.mip_filter = TextureMipFilter::none;
        break;
    case fastgltf::Filter::NearestMipMapNearest:
        imported.min_filter = TextureFilter::nearest;
        imported.mip_filter = TextureMipFilter::nearest;
        break;
    case fastgltf::Filter::LinearMipMapNearest:
        imported.mip_filter = TextureMipFilter::nearest;
        break;
    case fastgltf::Filter::NearestMipMapLinear:
        imported.min_filter = TextureFilter::nearest;
        break;
    case fastgltf::Filter::LinearMipMapLinear:
        break;
    }
    return imported;
}

[[nodiscard]] std::optional<std::span<const std::byte>>
memory_source(const fastgltf::DataSource& data)
{
    if (const auto* source = std::get_if<fastgltf::sources::Array>(&data)) {
        return std::span{source->bytes.data(), source->bytes.size()};
    }
    if (const auto* source = std::get_if<fastgltf::sources::Vector>(&data)) {
        return std::span{source->bytes};
    }
    if (const auto* source = std::get_if<fastgltf::sources::ByteView>(&data)) {
        return std::span{source->bytes.data(), source->bytes.size()};
    }
    return std::nullopt;
}

[[nodiscard]] std::span<const std::byte>
image_buffer_view(const fastgltf::Asset& asset, std::size_t view_index)
{
    const auto& view = asset.bufferViews.at(view_index);
    const auto& buffer = asset.buffers.at(view.bufferIndex);
    const auto bytes = memory_source(buffer.data);
    if (!bytes || view.byteOffset > buffer.byteLength ||
        view.byteLength > buffer.byteLength - view.byteOffset ||
        view.byteOffset > bytes->size() ||
        view.byteLength > bytes->size() - view.byteOffset) {
        throw std::runtime_error("glTF image buffer view " +
                                 std::to_string(view_index) +
                                 " extends beyond the loaded buffer.");
    }
    return bytes->subspan(view.byteOffset, view.byteLength);
}

class TextureImporter {
  public:
    TextureImporter(ImportedScene& scene,
                    const fastgltf::Asset& asset,
                    const std::filesystem::path& gltf_path)
        : scene_{scene}, asset_{asset}, gltf_path_{gltf_path},
          embedded_indices_(asset.images.size())
    {
    }

    [[nodiscard]] std::uint32_t add(std::size_t texture_index,
                                    TextureSemantic semantic)
    {
        ImportedTexture texture{
            .semantic = semantic,
            .sampler = sampler_for_texture(asset_, texture_index),
        };
        const auto image_index = asset_.textures.at(texture_index).imageIndex;
        if (image_index) {
            resolve_source(texture, *image_index);
        }
        if (texture.source_path.empty() && !texture.embedded_image) {
            scene_.warnings.push_back(
                "glTF " + std::string{texture_semantic_name(semantic)} +
                " texture " + std::to_string(texture_index) +
                " has no supported image source.");
        }
        scene_.textures.push_back(std::move(texture));
        return static_cast<std::uint32_t>(scene_.textures.size() - 1U);
    }

  private:
    void resolve_source(ImportedTexture& texture, std::size_t image_index)
    {
        const auto& data = asset_.images.at(image_index).data;
        if (const auto* source = std::get_if<fastgltf::sources::URI>(&data)) {
            if (source->uri->isLocalPath()) {
                texture.source_path =
                    (gltf_path_.parent_path() / source->uri->fspath())
                        .lexically_normal();
            }
            return;
        }

        auto& embedded = embedded_indices_.at(image_index);
        if (!embedded) {
            auto bytes = memory_source(data);
            if (const auto* view =
                    std::get_if<fastgltf::sources::BufferView>(&data)) {
                bytes = image_buffer_view(asset_, view->bufferViewIndex);
            }
            if (bytes) {
                const auto label = path_utf8(gltf_path_) +
                                   "#image=" + std::to_string(image_index);
                auto image = load_rgba8_image(*bytes, label);
                scene_.embedded_images.push_back(std::move(image));
                embedded = static_cast<std::uint32_t>(
                    scene_.embedded_images.size() - 1U);
            }
        }
        texture.embedded_image = embedded;
    }

    ImportedScene& scene_;
    const fastgltf::Asset& asset_;
    const std::filesystem::path& gltf_path_;
    std::vector<std::optional<std::uint32_t>> embedded_indices_;
};

void import_texture_slot(std::optional<std::uint32_t>& slot,
                         TextureImporter& textures,
                         const auto& info,
                         TextureSemantic semantic)
{
    if (info) {
        slot = textures.add(info->textureIndex, semantic);
    }
}

[[nodiscard]] ImportedMaterial import_material(TextureImporter& textures,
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
                        textures,
                        source.pbrData.baseColorTexture,
                        TextureSemantic::base_color_srgb);
    import_texture_slot(material.metallic_roughness_texture,
                        textures,
                        source.pbrData.metallicRoughnessTexture,
                        TextureSemantic::metallic_roughness_linear);
    import_texture_slot(material.normal_texture,
                        textures,
                        source.normalTexture,
                        TextureSemantic::normal_linear);
    import_texture_slot(material.occlusion_texture,
                        textures,
                        source.occlusionTexture,
                        TextureSemantic::occlusion_linear);
    import_texture_slot(material.emissive_texture,
                        textures,
                        source.emissiveTexture,
                        TextureSemantic::emissive_srgb);
    return material;
}

template <typename T>
[[nodiscard]] std::vector<T> read_accessor(const fastgltf::Asset& asset,
                                           std::size_t accessor_index)
{
    const auto& accessor = asset.accessors.at(accessor_index);
    if (fastgltf::validateAccessorBounds(asset, accessor) !=
        fastgltf::Error::None) {
        throw std::runtime_error("glTF accessor " +
                                 std::to_string(accessor_index) +
                                 " extends beyond the loaded buffer.");
    }
    std::vector<T> values(accessor.count);
    std::size_t index = 0;
    fastgltf::iterateAccessor<T>(
        asset, accessor, [&values, &index](const T& value) {
            values.at(index++) = value;
        });
    return values;
}

void generate_flat_normals(render::MeshData& mesh)
{
    std::vector<render::Vertex> corners;
    corners.reserve(mesh.indices.size());
    for (std::size_t base = 0; base < mesh.indices.size(); base += 3) {
        auto a = mesh.vertices[mesh.indices[base]];
        auto b = mesh.vertices[mesh.indices[base + 1]];
        auto c = mesh.vertices[mesh.indices[base + 2]];
        const auto normal =
            glm::cross(b.position - a.position, c.position - a.position);
        const auto length_squared = glm::dot(normal, normal);
        a.normal = b.normal = c.normal =
            length_squared > 0.0F && std::isfinite(length_squared)
                ? normal / std::sqrt(length_squared)
                : glm::vec3{0.0F, 1.0F, 0.0F};
        corners.insert(corners.end(), {a, b, c});
    }
    for (std::size_t index = 0; index < mesh.indices.size(); ++index) {
        mesh.indices[index] = static_cast<std::uint32_t>(index);
    }
    mesh.vertices = std::move(corners);
}

void optimize_mesh(render::MeshData& mesh, bool reorder_triangles)
{
    constexpr auto stride = sizeof(render::Vertex);
    const auto& vertex = mesh.vertices.front();
    const std::array streams{
        meshopt_Stream{&vertex.position, 3 * sizeof(float), stride},
        meshopt_Stream{&vertex.color, 3 * sizeof(float), stride},
        meshopt_Stream{&vertex.normal, 3 * sizeof(float), stride},
        meshopt_Stream{&vertex.uv, 2 * sizeof(float), stride},
        meshopt_Stream{&vertex.tangent, 4 * sizeof(float), stride},
    };
    std::vector<unsigned int> remap(mesh.vertices.size());
    const auto vertex_count =
        meshopt_generateVertexRemapMulti(remap.data(),
                                         mesh.indices.data(),
                                         mesh.indices.size(),
                                         mesh.vertices.size(),
                                         streams.data(),
                                         streams.size());
    std::vector<render::Vertex> remapped_vertices(vertex_count);
    meshopt_remapVertexBuffer(remapped_vertices.data(),
                              mesh.vertices.data(),
                              mesh.vertices.size(),
                              stride,
                              remap.data());
    auto* indices = mesh.indices.data();
    const auto index_count = mesh.indices.size();
    meshopt_remapIndexBuffer(indices, indices, index_count, remap.data());
    mesh.vertices = std::move(remapped_vertices);

    // Preserve the source triangle order when blending depends on it.
    if (reorder_triangles) {
        meshopt_optimizeVertexCache(
            indices, indices, index_count, vertex_count);
        meshopt_optimizeOverdraw(indices,
                                 indices,
                                 index_count,
                                 &mesh.vertices.front().position.x,
                                 vertex_count,
                                 stride,
                                 1.05F);
    }
    auto* vertices = mesh.vertices.data();
    const auto fetched = meshopt_optimizeVertexFetch(
        vertices, indices, index_count, vertices, vertex_count, stride);
    mesh.vertices.resize(fetched);
}

[[nodiscard]] ImportedPrimitive
import_primitive(const fastgltf::Asset& asset,
                 const fastgltf::Mesh& mesh,
                 const fastgltf::Primitive& primitive,
                 std::uint32_t primitive_index,
                 std::uint32_t material_index,
                 AlphaMode alpha_mode)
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
    const bool has_normals = normal_attribute != primitive.attributes.end();
    const bool has_tangents =
        has_normals && tangent_attribute != primitive.attributes.end();
    const bool has_uvs = uv_attribute != primitive.attributes.end();
    const auto normals =
        has_normals
            ? read_accessor<glm::vec3>(asset, normal_attribute->accessorIndex)
            : std::vector<glm::vec3>{};
    const auto uvs =
        has_uvs ? read_accessor<glm::vec2>(asset, uv_attribute->accessorIndex)
                : std::vector<glm::vec2>{};
    const auto tangents =
        has_tangents
            ? read_accessor<glm::vec4>(asset, tangent_attribute->accessorIndex)
            : std::vector<glm::vec4>{};
    if ((has_normals && normals.size() != positions.size()) ||
        (has_uvs && uvs.size() != positions.size()) ||
        (has_tangents && tangents.size() != positions.size())) {
        throw std::runtime_error(
            "glTF primitive vertex attribute counts do not match.");
    }

    render::MeshData mesh_data{};
    mesh_data.vertices.reserve(positions.size());
    for (std::size_t index = 0; index < positions.size(); ++index) {
        auto tangent =
            has_tangents ? tangents[index] : glm::vec4{1.0F, 0.0F, 0.0F, 1.0F};
        tangent.w = tangent.w < 0.0F ? -1.0F : 1.0F;
        mesh_data.vertices.push_back(render::Vertex{
            .position = positions[index],
            .color = {1.0F, 1.0F, 1.0F},
            .normal =
                has_normals ? normals[index] : glm::vec3{0.0F, 1.0F, 0.0F},
            .uv = has_uvs ? uvs[index] : glm::vec2{},
            .tangent = tangent,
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

    if (mesh_data.indices.empty() || mesh_data.indices.size() % 3 != 0 ||
        mesh_data.indices.size() > std::numeric_limits<std::uint32_t>::max() ||
        std::ranges::any_of(mesh_data.indices, [&](std::uint32_t index) {
            return index >= mesh_data.vertices.size();
        })) {
        throw std::runtime_error(
            "glTF primitive has invalid triangle indices.");
    }
    if (!has_normals) {
        generate_flat_normals(mesh_data);
    }
    if (!has_tangents) {
        render::generate_tangents(mesh_data);
    }
    optimize_mesh(mesh_data, alpha_mode != AlphaMode::blend);

    return ImportedPrimitive{
        .name = mesh.name.empty()
                    ? "primitive_" + std::to_string(primitive_index)
                    : to_std_string(mesh.name) + "_" +
                          std::to_string(primitive_index),
        .mesh = std::move(mesh_data),
        .material_index = material_index,
    };
}

void append_mesh_primitives(ImportedScene& scene,
                            const fastgltf::Asset& asset,
                            std::size_t mesh_index,
                            ImportedNode& node)
{
    const auto& mesh = asset.meshes.at(mesh_index);
    for (const auto& primitive : mesh.primitives) {
        if (primitive.materialIndex &&
            *primitive.materialIndex >= asset.materials.size()) {
            throw std::runtime_error(
                "glTF primitive material index is out of range.");
        }
        const auto material_index =
            primitive.materialIndex.value_or(asset.materials.size());
        if (!primitive.materialIndex &&
            scene.materials.size() == asset.materials.size()) {
            scene.materials.emplace_back();
        }
        const auto primitive_index =
            static_cast<std::uint32_t>(scene.primitives.size());
        scene.primitives.push_back(
            import_primitive(asset,
                             mesh,
                             primitive,
                             primitive_index,
                             static_cast<std::uint32_t>(material_index),
                             scene.materials.at(material_index).alpha_mode));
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
    TextureImporter textures{scene, asset.get(), path};
    scene.materials.reserve(asset->materials.size());
    for (const auto& material : asset->materials) {
        scene.materials.push_back(import_material(textures, material));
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
