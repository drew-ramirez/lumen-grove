#include "assets/ImageLoader.hpp"

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace lg::assets {
namespace {

using StbiPixels = std::unique_ptr<stbi_uc, decltype(&stbi_image_free)>;

} // namespace

ImageData load_rgba8_image(const std::filesystem::path& path,
                           bool flip_vertically)
{
    stbi_set_flip_vertically_on_load_thread(flip_vertically ? 1 : 0);

    int width = 0;
    int height = 0;
    int source_channels = 0;
    const std::string filename = path.string();
    StbiPixels decoded{stbi_load(filename.c_str(),
                                 &width,
                                 &height,
                                 &source_channels,
                                 STBI_rgb_alpha),
                       stbi_image_free};
    if (decoded == nullptr) {
        const char* reason = stbi_failure_reason();
        throw std::runtime_error("Failed to load image '" + filename + "': " +
                                 (reason == nullptr ? "unknown" : reason));
    }
    if (width <= 0 || height <= 0) {
        throw std::runtime_error("Image '" + filename +
                                 "' decoded with invalid dimensions.");
    }

    constexpr int rgba_channels = 4;
    const auto byte_count = static_cast<std::size_t>(width) *
                            static_cast<std::size_t>(height) *
                            static_cast<std::size_t>(rgba_channels);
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

} // namespace lg::assets
