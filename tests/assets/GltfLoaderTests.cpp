#include "assets/GltfLoader.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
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

} // namespace

TEST_CASE("glTF loader imports external-buffer mesh", "[assets][gltf]")
{
    const auto dir = make_temp_dir();
    const auto bytes = triangle_bytes();
    write_bytes(dir / "scene.bin", bytes);
    write_text(dir / "scene.gltf", R"({
  "asset": {"version": "2.0"},
  "scene": 0,
  "scenes": [{"nodes": [0]}],
  "nodes": [{"mesh": 0}],
  "meshes": [{"name": "Triangle", "primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2}, "indices": 3}]}],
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
})");

    const auto scene = lg::assets::load_gltf_scene(dir / "scene.gltf");
    const auto merged = lg::assets::merge_gltf_primitives(scene);

    REQUIRE(scene.primitives.size() == 1);
    REQUIRE(scene.primitives.front().mesh.vertices.size() == 3);
    REQUIRE(scene.primitives.front().mesh.indices.size() == 3);
    REQUIRE(scene.primitives.front().material_index == 0);
    REQUIRE(merged.vertices.size() == 3);
    REQUIRE(merged.indices.size() == 3);
}