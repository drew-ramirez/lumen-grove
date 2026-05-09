#pragma once

#include <cstddef>
#include <filesystem>
#include <vector>

namespace lg::assets {

struct ImageData {
    int width{0};
    int height{0};
    int source_channels{0};
    int channels{4};
    std::vector<std::byte> pixels{};
};

[[nodiscard]] ImageData load_rgba8_image(const std::filesystem::path& path,
                                         bool flip_vertically = false);

} // namespace lg::assets
