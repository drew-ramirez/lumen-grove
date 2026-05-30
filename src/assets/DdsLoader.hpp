#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace lg::assets {

enum class DdsFormat {
    bc1_rgba,
    bc2_rgba,
    bc3_rgba,
    bc4_unorm,
    bc4_snorm,
    bc5_unorm,
    bc5_snorm,
    bc6h_ufloat,
    bc6h_sfloat,
    bc7_rgba,
};

struct DdsMipData {
    std::uint32_t width{0};
    std::uint32_t height{0};
    std::size_t offset{0};
    std::size_t size{0};
};

struct DdsImageData {
    std::uint32_t width{0};
    std::uint32_t height{0};
    DdsFormat format{DdsFormat::bc1_rgba};
    std::vector<DdsMipData> mips{};
    std::vector<std::byte> pixels{};
};

[[nodiscard]] bool is_dds_image_path(const std::filesystem::path& path);
[[nodiscard]] std::filesystem::path
dds_sidecar_path(const std::filesystem::path& source_path);
[[nodiscard]] DdsImageData load_dds_image(const std::filesystem::path& path);

} // namespace lg::assets
