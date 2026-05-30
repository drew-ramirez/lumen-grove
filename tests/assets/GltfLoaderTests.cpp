#include "assets/AssetPaths.hpp"
#include "assets/GltfLoader.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

[[nodiscard]] std::filesystem::path make_temp_dir()
{
    const auto stamp =
        std::chrono::steady_clock::now().time_since_epoch().count();
    auto path = std::filesystem::temp_directory_path() /
                ("lumen_grove_gltf_tests_" + std::to_string(stamp));
    std::filesystem::create_directories(path);
    return path;
}

void write_text(const std::filesystem::path& path, std::string_view text)
{
    std::ofstream file{path, std::ios::binary};
    file << text;
}

void write_bytes(const std::filesystem::path& path,
                 std::span<const std::byte> bytes)
{
    std::ofstream file{path, std::ios::binary};
    file.write(reinterpret_cast<const char*>(bytes.data()),
               static_cast<std::streamsize>(bytes.size()));
}

template <typename T>
void append_value(std::vector<std::byte>& bytes, const T& value)
{
    const auto raw = std::as_bytes(std::span{&value, 1});
    bytes.insert(bytes.end(), raw.begin(), raw.end());
}

template <typename T, std::size_t Count>
void append_array(std::vector<std::byte>& bytes,
                  const std::array<T, Count>& values)
{
    const auto raw = std::as_bytes(std::span{values});
    bytes.insert(bytes.end(), raw.begin(), raw.end());
}

[[nodiscard]] std::vector<std::byte> triangle_bytes()
{
    const std::array<float, 24> floats{
        0.0F, 0.55F, 0.0F, -0.55F, -0.55F, 0.0F, 0.55F, -0.55F,
        0.0F, 0.0F,  0.0F, 1.0F,   0.0F,   0.0F, 1.0F,  0.0F,
        0.0F, 1.0F,  0.5F, 0.0F,   0.0F,   1.0F, 1.0F,  1.0F,
    };
    const std::array<std::uint16_t, 3> indices{0, 1, 2};

    std::vector<std::byte> bytes{};
    append_array(bytes, floats);
    append_array(bytes, indices);
    return bytes;
}

[[nodiscard]] std::string external_scene_json(std::string_view mesh,
                                              std::string_view nodes,
                                              std::string_view materials)
{
    return std::string{R"({
  "asset": {"version": "2.0"},
  "scene": 0,
  "scenes": [{"nodes": [0]}],
  "nodes": )"} +
           std::string{nodes} + R"(,
  "meshes": [)" +
           std::string{mesh} + R"(],
  "materials": )" +
           std::string{materials} + R"(,
  "buffers": [{"uri": "scene.bin", "byteLength": 102}],
  "bufferViews": [
    {"buffer": 0, "byteOffset": 0, "byteLength": 36},
    {"buffer": 0, "byteOffset": 36, "byteLength": 36},
    {"buffer": 0, "byteOffset": 72, "byteLength": 24},
    {"buffer": 0, "byteOffset": 96, "byteLength": 6}
  ],
  "accessors": [
    {"bufferView": 0, "componentType": 5126, "count": 3, "type": "VEC3"},
    {"bufferView": 1, "componentType": 5126, "count": 3, "type": "VEC3"},
    {"bufferView": 2, "componentType": 5126, "count": 3, "type": "VEC2"},
    {"bufferView": 3, "componentType": 5123, "count": 3, "type": "SCALAR"}
  ]
})";
}

void append_padded_ascii(std::vector<std::byte>& bytes,
                         std::string_view text,
                         char pad)
{
    for (const auto character : text) {
        bytes.push_back(std::byte{static_cast<unsigned char>(character)});
    }
    while ((bytes.size() % 4U) != 0U) {
        bytes.push_back(std::byte{static_cast<unsigned char>(pad)});
    }
}

[[nodiscard]] std::vector<std::byte> make_glb(std::string_view json,
                                              std::span<const std::byte> bin)
{
    std::vector<std::byte> json_bytes{};
    append_padded_ascii(json_bytes, json, ' ');
    std::vector<std::byte> bin_bytes{bin.begin(), bin.end()};
    while ((bin_bytes.size() % 4U) != 0U) {
        bin_bytes.push_back(std::byte{0});
    }

    std::vector<std::byte> glb{};
    const auto total_length = static_cast<std::uint32_t>(
        12U + 8U + json_bytes.size() + 8U + bin_bytes.size());
    append_value(glb, std::uint32_t{0x46546C67U});
    append_value(glb, std::uint32_t{2U});
    append_value(glb, total_length);
    append_value(glb, static_cast<std::uint32_t>(json_bytes.size()));
    append_value(glb, std::uint32_t{0x4E4F534AU});
    glb.insert(glb.end(), json_bytes.begin(), json_bytes.end());
    append_value(glb, static_cast<std::uint32_t>(bin_bytes.size()));
    append_value(glb, std::uint32_t{0x004E4942U});
    glb.insert(glb.end(), bin_bytes.begin(), bin_bytes.end());
    return glb;
}

} // namespace

TEST_CASE("glTF loader imports external-buffer mesh and material defaults",
          "[assets][gltf]")
{
    const auto dir = make_temp_dir();
    const auto bytes = triangle_bytes();
    write_bytes(dir / "scene.bin", bytes);
    write_text(
        dir / "scene.gltf",
        external_scene_json(
            R"({"primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2}, "indices": 3, "material": 0}]})",
            R"([{"mesh": 0}])",
            R"([{}])"));

    const auto scene = lg::assets::load_gltf_scene(dir / "scene.gltf");

    REQUIRE(scene.materials.size() == 1);
    REQUIRE(scene.materials.front().base_color_factor.r == 1.0F);
    REQUIRE(scene.materials.front().metallic_factor == 1.0F);
    REQUIRE(scene.materials.front().roughness_factor == 1.0F);
    REQUIRE_FALSE(scene.materials.front().base_color_texture);
    REQUIRE(scene.primitives.size() == 1);
    REQUIRE(scene.primitives.front().mesh.vertices.size() == 3);
    REQUIRE(scene.primitives.front().mesh.indices.size() == 3);
}

TEST_CASE("glTF loader imports binary GLB data", "[assets][gltf]")
{
    const auto dir = make_temp_dir();
    const auto bytes = triangle_bytes();
    const std::string json = R"({
  "asset": {"version": "2.0"},
  "scene": 0,
  "scenes": [{"nodes": [0]}],
  "nodes": [{"mesh": 0}],
  "meshes": [{"primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2}, "indices": 3}]}],
  "buffers": [{"byteLength": 102}],
  "bufferViews": [
    {"buffer": 0, "byteOffset": 0, "byteLength": 36},
    {"buffer": 0, "byteOffset": 36, "byteLength": 36},
    {"buffer": 0, "byteOffset": 72, "byteLength": 24},
    {"buffer": 0, "byteOffset": 96, "byteLength": 6}
  ],
  "accessors": [
    {"bufferView": 0, "componentType": 5126, "count": 3, "type": "VEC3"},
    {"bufferView": 1, "componentType": 5126, "count": 3, "type": "VEC3"},
    {"bufferView": 2, "componentType": 5126, "count": 3, "type": "VEC2"},
    {"bufferView": 3, "componentType": 5123, "count": 3, "type": "SCALAR"}
  ]
})";
    const auto glb = make_glb(json, bytes);
    write_bytes(dir / "scene.glb", glb);

    const auto scene = lg::assets::load_gltf_scene(dir / "scene.glb");

    REQUIRE(scene.primitives.size() == 1);
    REQUIRE(scene.primitives.front().mesh.vertices.size() == 3);
    REQUIRE(scene.primitives.front().material_index == 0);
}

TEST_CASE("glTF loader resolves Boom Box external texture source paths",
          "[assets][gltf]")
{
    const auto gltf_path =
        lg::assets::asset_path("models/gltf/boombox/BoomBox.gltf");
    const auto texture_path = [](std::string_view filename) {
        return (lg::assets::asset_path("textures/material_viewer/boombox") /
                filename)
            .lexically_normal();
    };

    const auto scene = lg::assets::load_gltf_scene(gltf_path);

    REQUIRE(scene.warnings.empty());
    REQUIRE(scene.materials.size() == 1);
    REQUIRE(scene.textures.size() == 5);
    const auto& material = scene.materials.front();
    REQUIRE(material.base_color_texture);
    REQUIRE(material.metallic_roughness_texture);
    REQUIRE(material.normal_texture);
    REQUIRE(material.occlusion_texture);
    REQUIRE(material.emissive_texture);

    REQUIRE(scene.textures.at(*material.base_color_texture).source_path ==
            texture_path("BoomBox_baseColor.png"));
    REQUIRE(
        scene.textures.at(*material.metallic_roughness_texture).source_path ==
        texture_path("BoomBox_occlusionRoughnessMetallic.png"));
    REQUIRE(scene.textures.at(*material.normal_texture).source_path ==
            texture_path("BoomBox_normal.png"));
    REQUIRE(scene.textures.at(*material.occlusion_texture).source_path ==
            texture_path("BoomBox_occlusionRoughnessMetallic.png"));
    REQUIRE(scene.textures.at(*material.emissive_texture).source_path ==
            texture_path("BoomBox_emissive.png"));
}

TEST_CASE("glTF loader reports unsupported required extensions",
          "[assets][gltf]")
{
    const auto dir = make_temp_dir();
    write_text(dir / "unsupported.gltf", R"({
  "asset": {"version": "2.0"},
  "extensionsRequired": ["KHR_materials_transmission"],
  "scene": 0,
  "scenes": [{"nodes": []}]
})");

    try {
        (void)lg::assets::load_gltf_scene(dir / "unsupported.gltf");
        FAIL("Expected glTF loading to reject the required extension.");
    } catch (const std::runtime_error& error) {
        REQUIRE(std::string{error.what()}.find("unsupported glTF extension") !=
                std::string::npos);
    }
}

TEST_CASE("glTF loader preserves primitive materials and node hierarchy",
          "[assets][gltf]")
{
    const auto dir = make_temp_dir();
    const auto bytes = triangle_bytes();
    write_bytes(dir / "scene.bin", bytes);
    write_text(dir / "scene.gltf",
               external_scene_json(
                   R"({"primitives": [
      {"attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2}, "indices": 3, "material": 0},
      {"attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2}, "indices": 3, "material": 1}
    ]})",
                   R"([
      {"name": "parent", "translation": [1.0, 0.0, 0.0], "children": [1]},
      {"name": "child", "translation": [0.0, 2.0, 0.0], "mesh": 0}
    ])",
                   R"([
      {"name": "matte", "pbrMetallicRoughness": {"metallicFactor": 0.0, "roughnessFactor": 0.8}},
      {"name": "masked", "alphaMode": "MASK", "doubleSided": true}
    ])"));

    const auto scene = lg::assets::load_gltf_scene(dir / "scene.gltf");
    const auto merged = lg::assets::merge_gltf_primitives(scene);

    REQUIRE(scene.primitives.size() == 2);
    REQUIRE(scene.primitives[0].material_index == 0);
    REQUIRE(scene.primitives[1].material_index == 1);
    REQUIRE(scene.materials[1].alpha_mode == lg::assets::AlphaMode::mask);
    REQUIRE(scene.materials[1].double_sided);
    REQUIRE(scene.nodes.at(1).world_from_node[3].x == 1.0F);
    REQUIRE(scene.nodes.at(1).world_from_node[3].y == 2.0F);
    REQUIRE(merged.vertices.size() == 6);
    REQUIRE(merged.indices.size() == 6);
}

TEST_CASE("glTF loader maps alpha mask and blend modes intentionally",
          "[assets][gltf][transparency]")
{
    const auto dir = make_temp_dir();
    const auto bytes = triangle_bytes();
    write_bytes(dir / "scene.bin", bytes);
    write_text(
        dir / "scene.gltf",
        external_scene_json(
            R"({"primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2}, "indices": 3, "material": 1}]})",
            R"([{"mesh": 0}])",
            R"([
      {"name": "cutout", "alphaMode": "MASK", "alphaCutoff": 0.25},
      {"name": "glass", "alphaMode": "BLEND"}
    ])"));

    const auto scene = lg::assets::load_gltf_scene(dir / "scene.gltf");

    REQUIRE(scene.materials[0].alpha_mode == lg::assets::AlphaMode::mask);
    REQUIRE(scene.materials[0].alpha_cutoff == 0.25F);
    REQUIRE(scene.materials[1].alpha_mode == lg::assets::AlphaMode::blend);
    REQUIRE(scene.primitives.front().material_index == 1);

    const auto gpu_material = lg::assets::material_gpu_data(scene.materials[0]);
    REQUIRE(gpu_material.material_controls.x ==
            static_cast<float>(lg::render::MaterialAlphaMode::mask));
    REQUIRE(gpu_material.material_controls.y == 0.25F);
}
