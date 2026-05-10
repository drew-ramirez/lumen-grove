#include "assets/AssetPaths.hpp"
#include "assets/ImageLoader.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <filesystem>
#include <fstream>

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
