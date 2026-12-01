#include "assets/AssetPaths.hpp"
#include "assets/DdsLoader.hpp"
#include "assets/ImageLoader.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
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

void write_u32(std::ofstream& file, std::uint32_t value)
{
    file.write(reinterpret_cast<const char*>(&value), sizeof(value));
}

void write_minimal_bc1_dds(const std::filesystem::path& path)
{
    std::ofstream file{path, std::ios::binary};
    REQUIRE(file.is_open());

    constexpr std::uint32_t fourcc_dxt1 = 0x31545844U;
    write_u32(file, 0x20534444U);
    write_u32(file, 124U);
    write_u32(file, 0U);
    write_u32(file, 4U);
    write_u32(file, 4U);
    write_u32(file, 0U);
    write_u32(file, 0U);
    write_u32(file, 2U);
    for (int index = 0; index < 11; ++index) {
        write_u32(file, 0U);
    }
    write_u32(file, 32U);
    write_u32(file, 0x4U);
    write_u32(file, fourcc_dxt1);
    for (int index = 0; index < 5; ++index) {
        write_u32(file, 0U);
    }
    write_u32(file, 0x1000U);
    write_u32(file, 0U);
    write_u32(file, 0U);
    write_u32(file, 0U);
    write_u32(file, 0U);

    constexpr std::array<unsigned char, 16> mip_data{
        0x00,
        0xF8,
        0xE0,
        0x07,
        0xAA,
        0xAA,
        0xAA,
        0xAA,
        0x00,
        0xF8,
        0xE0,
        0x07,
        0x55,
        0x55,
        0x55,
        0x55,
    };
    file.write(reinterpret_cast<const char*>(mip_data.data()),
               static_cast<std::streamsize>(mip_data.size()));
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

TEST_CASE("DDS loader imports BC texture metadata and mip layout",
          "[assets][image][dds]")
{
    const auto path =
        std::filesystem::temp_directory_path() / "lumen_grove_minimal_bc1.dds";
    write_minimal_bc1_dds(path);

    const auto image = lg::assets::load_dds_image(path);
    std::filesystem::remove(path);

    REQUIRE(image.width == 4U);
    REQUIRE(image.height == 4U);
    REQUIRE(image.format == lg::assets::DdsFormat::bc1_rgba);
    REQUIRE(image.mips.size() == 2U);
    REQUIRE(image.mips.at(0).offset == 0U);
    REQUIRE(image.mips.at(0).size == 8U);
    REQUIRE(image.mips.at(1).offset == 8U);
    REQUIRE(image.mips.at(1).size == 8U);
    REQUIRE(image.pixels.size() == 16U);
}

TEST_CASE("DDS sidecar path replaces glTF image extension",
          "[assets][image][dds]")
{
    const auto sidecar = lg::assets::dds_sidecar_path(
        std::filesystem::path{"textures/bistro/example_ddna.png"});

    REQUIRE(sidecar.generic_string() == "textures/bistro/example_ddna.dds");
    REQUIRE(lg::assets::is_dds_image_path(sidecar));
}

TEST_CASE("Image loader preserves row order for Unicode file paths",
          "[assets][image]")
{
    const auto path = std::filesystem::temp_directory_path() /
                      std::filesystem::path{u8"lumen_grove_origin_\u96ea.ppm"};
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
