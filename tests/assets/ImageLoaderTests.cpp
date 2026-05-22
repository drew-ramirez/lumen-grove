#include "assets/AssetPaths.hpp"
#include "assets/ImageLoader.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <filesystem>
#include <fstream>

namespace {

void write_ppm_face(const std::filesystem::path& path,
                    int width,
                    int height,
                    const std::array<int, 3>& color)
{
    std::ofstream file{path};
    REQUIRE(file.is_open());
    file << "P3\n" << width << " " << height << "\n255\n";
    for (int pixel = 0; pixel < width * height; ++pixel) {
        file << color[0] << " " << color[1] << " " << color[2] << "\n";
    }
}

} // namespace

TEST_CASE("Image loader decodes test texture as RGBA8", "[assets][image]")
{
    const auto image = lg::assets::load_rgba8_image(
        lg::assets::asset_path("textures/checker.ppm"));

    REQUIRE(image.width == 4);
    REQUIRE(image.height == 4);
    REQUIRE(image.channels == 4);
    REQUIRE(image.source_channels == 3);
    REQUIRE(image.pixels.size() == 4U * 4U * 4U);
}

TEST_CASE("Image loader decodes Boom Box PNG material texture as RGBA8",
          "[assets][image]")
{
    const auto image = lg::assets::load_rgba8_image(lg::assets::asset_path(
        "textures/material_viewer/boombox/BoomBox_baseColor.png"));

    REQUIRE(image.width > 0);
    REQUIRE(image.height > 0);
    REQUIRE(image.channels == 4);
    REQUIRE(image.source_channels >= 3);
    REQUIRE(image.pixels.size() == static_cast<std::size_t>(image.width) *
                                       static_cast<std::size_t>(image.height) *
                                       4U);
}

TEST_CASE("Image loader decodes ASCII flat normal map asset", "[assets][image]")
{
    const auto image = lg::assets::load_rgba8_image(
        lg::assets::asset_path("textures/flat_normal.ppm"));

    REQUIRE(image.width == 2);
    REQUIRE(image.height == 2);
    REQUIRE(image.channels == 4);
    REQUIRE(image.source_channels == 3);
    REQUIRE(std::to_integer<int>(image.pixels.at(0)) == 128);
    REQUIRE(std::to_integer<int>(image.pixels.at(1)) == 128);
    REQUIRE(std::to_integer<int>(image.pixels.at(2)) == 255);
    REQUIRE(std::to_integer<int>(image.pixels.at(3)) == 255);
}

TEST_CASE("Image loader preserves file row order unless explicitly flipped",
          "[assets][image]")
{
    const auto path = std::filesystem::temp_directory_path() /
                      "lumen_grove_image_loader_origin_test.ppm";
    {
        std::ofstream file{path, std::ios::binary};
        REQUIRE(file.is_open());
        file << "P6\n2 2\n255\n";
        constexpr std::array<unsigned char, 12> pixels{
            255,
            0,
            0,
            0,
            255,
            0,
            0,
            0,
            255,
            255,
            255,
            255,
        };
        file.write(reinterpret_cast<const char*>(pixels.data()),
                   static_cast<std::streamsize>(pixels.size()));
    }

    const auto default_image = lg::assets::load_rgba8_image(path);
    const auto flipped_image = lg::assets::load_rgba8_image(path, true);
    std::filesystem::remove(path);

    REQUIRE(std::to_integer<int>(default_image.pixels.at(0)) == 255);
    REQUIRE(std::to_integer<int>(default_image.pixels.at(1)) == 0);
    REQUIRE(std::to_integer<int>(default_image.pixels.at(2)) == 0);
    REQUIRE(std::to_integer<int>(flipped_image.pixels.at(0)) == 0);
    REQUIRE(std::to_integer<int>(flipped_image.pixels.at(1)) == 0);
    REQUIRE(std::to_integer<int>(flipped_image.pixels.at(2)) == 255);
}

TEST_CASE("Image loader validates six square cubemap faces", "[assets][image]")
{
    const auto base = std::filesystem::temp_directory_path();
    std::array<std::filesystem::path, lg::assets::cubemap_face_count> paths{};
    for (std::size_t index = 0; index < paths.size(); ++index) {
        paths[index] = base / ("lumen_grove_cubemap_face_" +
                               std::to_string(index) + ".ppm");
        write_ppm_face(
            paths[index],
            2,
            2,
            std::array<int, 3>{static_cast<int>(index) * 20, 64, 128});
    }

    const auto cubemap = lg::assets::load_rgba8_cubemap(paths);
    for (const auto& path : paths) {
        std::filesystem::remove(path);
    }

    REQUIRE(cubemap.size == 2);
    REQUIRE(cubemap.channels == 4);
    REQUIRE(cubemap.faces.front().pixels.size() == 2U * 2U * 4U);
}

TEST_CASE("Image loader rejects non-square cubemap faces", "[assets][image]")
{
    const auto base = std::filesystem::temp_directory_path();
    std::array<std::filesystem::path, lg::assets::cubemap_face_count> paths{};
    for (std::size_t index = 0; index < paths.size(); ++index) {
        paths[index] = base / ("lumen_grove_bad_cubemap_face_" +
                               std::to_string(index) + ".ppm");
        write_ppm_face(paths[index],
                       index == 3 ? 4 : 2,
                       2,
                       std::array<int, 3>{128, 64, 32});
    }

    REQUIRE_THROWS_AS(lg::assets::load_rgba8_cubemap(paths),
                      std::runtime_error);
    for (const auto& path : paths) {
        std::filesystem::remove(path);
    }
}
