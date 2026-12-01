#include "assets/ImageLoader.hpp"

#include "core/PathText.hpp"

#ifdef _WIN32
#define STBI_WINDOWS_UTF8
#endif
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace lg::assets {
namespace {

using StbiPixels = std::unique_ptr<stbi_uc, decltype(&stbi_image_free)>;

[[nodiscard]] ImageData copy_rgba8(const StbiPixels& decoded,
                                   int width,
                                   int height,
                                   int source_channels,
                                   std::string_view label)
{
    if (width <= 0 || height <= 0) {
        throw std::runtime_error("Image '" + std::string{label} +
                                 "' decoded with invalid dimensions.");
    }
    constexpr int rgba_channels = 4;
    const auto byte_count = static_cast<std::size_t>(width) *
                            static_cast<std::size_t>(height) * rgba_channels;
    std::vector<std::byte> pixels(byte_count);
    std::memcpy(pixels.data(), decoded.get(), byte_count);
    return ImageData{
        .width = width,
        .height = height,
        .source_channels = source_channels,
        .channels = rgba_channels,
        .pixels = std::move(pixels),
    };
}

[[nodiscard]] std::runtime_error image_decode_error(std::string_view label)
{
    const char* reason = stbi_failure_reason();
    return std::runtime_error("Failed to load image '" + std::string{label} +
                              "': " + (reason == nullptr ? "unknown" : reason));
}

[[nodiscard]] std::string read_ppm_token(std::istream& stream,
                                         const std::string& filename)
{
    std::string token;
    while (stream >> token) {
        if (!token.empty() && token.front() == '#') {
            stream.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            continue;
        }
        return token;
    }
    throw std::runtime_error("Unexpected end of ASCII PPM '" + filename + "'.");
}

[[nodiscard]] int read_ppm_integer(std::istream& stream,
                                   const std::string& filename)
{
    const std::string token = read_ppm_token(stream, filename);
    try {
        return std::stoi(token);
    } catch (const std::exception&) {
        throw std::runtime_error("Invalid integer token '" + token +
                                 "' in ASCII PPM '" + filename + "'.");
    }
}

[[nodiscard]] ImageData load_ascii_ppm3(const std::filesystem::path& path)
{
    const auto filename = path_utf8(path);
    std::ifstream file{path};
    if (!file.is_open()) {
        throw std::runtime_error("Failed to open ASCII PPM '" + filename +
                                 "'.");
    }

    if (read_ppm_token(file, filename) != "P3") {
        throw std::runtime_error("Image '" + filename +
                                 "' is not an ASCII PPM P3 file.");
    }

    const int width = read_ppm_integer(file, filename);
    const int height = read_ppm_integer(file, filename);
    const int max_value = read_ppm_integer(file, filename);
    if (width <= 0 || height <= 0 || max_value <= 0) {
        throw std::runtime_error("ASCII PPM '" + filename +
                                 "' has invalid dimensions or range.");
    }

    constexpr int rgba_channels = 4;
    const auto pixel_count =
        static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    std::vector<std::byte> pixels(pixel_count * rgba_channels);
    for (std::size_t pixel = 0; pixel < pixel_count; ++pixel) {
        const int red = read_ppm_integer(file, filename);
        const int green = read_ppm_integer(file, filename);
        const int blue = read_ppm_integer(file, filename);
        const std::array channels{red, green, blue};
        for (std::size_t channel = 0; channel < channels.size(); ++channel) {
            const int value = std::clamp(channels[channel], 0, max_value);
            pixels[pixel * rgba_channels + channel] = static_cast<std::byte>(
                (value * 255 + max_value / 2) / max_value);
        }
        pixels[pixel * rgba_channels + 3U] = static_cast<std::byte>(255);
    }

    return ImageData{
        .width = width,
        .height = height,
        .source_channels = 3,
        .channels = rgba_channels,
        .pixels = std::move(pixels),
    };
}

} // namespace

ImageData load_rgba8_image(const std::filesystem::path& path,
                           bool flip_vertically)
{
    stbi_set_flip_vertically_on_load_thread(flip_vertically ? 1 : 0);

    int width = 0;
    int height = 0;
    int source_channels = 0;
    const auto filename = path_utf8(path);
    StbiPixels decoded{stbi_load(filename.c_str(),
                                 &width,
                                 &height,
                                 &source_channels,
                                 STBI_rgb_alpha),
                       stbi_image_free};
    if (decoded == nullptr) {
        try {
            return load_ascii_ppm3(path);
        } catch (const std::exception&) {
        }
        throw image_decode_error(filename);
    }
    return copy_rgba8(decoded, width, height, source_channels, filename);
}

ImageData load_rgba8_image(std::span<const std::byte> encoded,
                           std::string_view label)
{
    if (encoded.empty() ||
        encoded.size() >
            static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        throw std::runtime_error("Image '" + std::string{label} +
                                 "' has an invalid encoded byte count.");
    }
    stbi_set_flip_vertically_on_load_thread(0);
    int width = 0;
    int height = 0;
    int source_channels = 0;
    StbiPixels decoded{
        stbi_load_from_memory(reinterpret_cast<const stbi_uc*>(encoded.data()),
                              static_cast<int>(encoded.size()),
                              &width,
                              &height,
                              &source_channels,
                              STBI_rgb_alpha),
        stbi_image_free};
    if (decoded == nullptr) {
        throw image_decode_error(label);
    }
    return copy_rgba8(decoded, width, height, source_channels, label);
}

CubemapImageData load_rgba8_cubemap(
    const std::array<std::filesystem::path, cubemap_face_count>& face_paths,
    bool flip_vertically)
{
    CubemapImageData cubemap{};
    for (std::size_t index = 0; index < face_paths.size(); ++index) {
        cubemap.faces[index] =
            load_rgba8_image(face_paths[index], flip_vertically);
        const auto& face = cubemap.faces[index];
        if (face.width <= 0 || face.height <= 0 || face.width != face.height) {
            throw std::runtime_error("Cubemap face '" +
                                     path_utf8(face_paths[index]) +
                                     "' must be square.");
        }
        if (face.channels != 4 || face.pixels.empty()) {
            throw std::runtime_error("Cubemap face '" +
                                     path_utf8(face_paths[index]) +
                                     "' must be RGBA8.");
        }
        if (index == 0) {
            cubemap.size = face.width;
            cubemap.channels = face.channels;
        } else if (face.width != cubemap.size ||
                   face.channels != cubemap.channels) {
            throw std::runtime_error(
                "Cubemap faces must share dimensions and channel count.");
        }
    }
    return cubemap;
}

} // namespace lg::assets
