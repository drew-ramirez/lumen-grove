#pragma once

#include <array>
#include <cstddef>
#include <filesystem>
#include <span>
#include <string_view>
#include <vector>

namespace lg::assets {

struct ImageData {
    int width{0};
    int height{0};
    int source_channels{0};
    int channels{4};
    std::vector<std::byte> pixels{};
};

inline constexpr std::size_t cubemap_face_count = 6;

struct CubemapImageData {
    int size{0};
    int channels{4};
    std::array<ImageData, cubemap_face_count> faces{};
};

[[nodiscard]] ImageData load_rgba8_image(const std::filesystem::path& path,
                                         bool flip_vertically = false);
[[nodiscard]] ImageData load_rgba8_image(std::span<const std::byte> encoded,
                                         std::string_view label);
[[nodiscard]] CubemapImageData load_rgba8_cubemap(
    const std::array<std::filesystem::path, cubemap_face_count>& face_paths,
    bool flip_vertically = false);

} // namespace lg::assets
