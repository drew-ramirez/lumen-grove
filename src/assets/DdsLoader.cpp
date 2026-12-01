#include "assets/DdsLoader.hpp"

#include "core/PathText.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace lg::assets {
namespace {

constexpr std::uint32_t dds_magic = 0x20534444U;
constexpr std::uint32_t dds_header_size = 124U;
constexpr std::uint32_t dds_pixel_format_size = 32U;
constexpr std::uint32_t dds_fourcc_flag = 0x4U;
constexpr std::uint32_t dds_caps2_cubemap = 0x200U;
constexpr std::uint32_t dds_caps2_volume = 0x200000U;
constexpr std::uint32_t dds_dimension_texture2d = 3U;

constexpr std::uint32_t dxgi_format_bc1_unorm = 71U;
constexpr std::uint32_t dxgi_format_bc1_unorm_srgb = 72U;
constexpr std::uint32_t dxgi_format_bc2_unorm = 74U;
constexpr std::uint32_t dxgi_format_bc2_unorm_srgb = 75U;
constexpr std::uint32_t dxgi_format_bc3_unorm = 77U;
constexpr std::uint32_t dxgi_format_bc3_unorm_srgb = 78U;
constexpr std::uint32_t dxgi_format_bc4_unorm = 80U;
constexpr std::uint32_t dxgi_format_bc4_snorm = 81U;
constexpr std::uint32_t dxgi_format_bc5_unorm = 83U;
constexpr std::uint32_t dxgi_format_bc5_snorm = 84U;
constexpr std::uint32_t dxgi_format_bc6h_uf16 = 95U;
constexpr std::uint32_t dxgi_format_bc6h_sf16 = 96U;
constexpr std::uint32_t dxgi_format_bc7_unorm = 98U;
constexpr std::uint32_t dxgi_format_bc7_unorm_srgb = 99U;

struct DdsPixelFormat {
    std::uint32_t size;
    std::uint32_t flags;
    std::uint32_t four_cc;
    std::uint32_t rgb_bit_count;
    std::uint32_t red_bit_mask;
    std::uint32_t green_bit_mask;
    std::uint32_t blue_bit_mask;
    std::uint32_t alpha_bit_mask;
};

struct DdsHeader {
    std::uint32_t size;
    std::uint32_t flags;
    std::uint32_t height;
    std::uint32_t width;
    std::uint32_t pitch_or_linear_size;
    std::uint32_t depth;
    std::uint32_t mip_map_count;
    std::array<std::uint32_t, 11> reserved1;
    DdsPixelFormat pixel_format;
    std::uint32_t caps;
    std::uint32_t caps2;
    std::uint32_t caps3;
    std::uint32_t caps4;
    std::uint32_t reserved2;
};

struct DdsHeaderDx10 {
    std::uint32_t dxgi_format;
    std::uint32_t resource_dimension;
    std::uint32_t misc_flag;
    std::uint32_t array_size;
    std::uint32_t misc_flags2;
};

static_assert(sizeof(DdsPixelFormat) == dds_pixel_format_size);
static_assert(sizeof(DdsHeader) == dds_header_size);
static_assert(sizeof(DdsHeaderDx10) == 20U);

[[nodiscard]] constexpr std::uint32_t four_cc(const char (&text)[5]) noexcept
{
    return (static_cast<std::uint32_t>(text[0]) << 0U) |
           (static_cast<std::uint32_t>(text[1]) << 8U) |
           (static_cast<std::uint32_t>(text[2]) << 16U) |
           (static_cast<std::uint32_t>(text[3]) << 24U);
}

template <typename T>
void read_exact(std::ifstream& file, T& value, const std::string& filename)
{
    file.read(reinterpret_cast<char*>(&value), sizeof(T));
    if (!file) {
        throw std::runtime_error("DDS '" + filename +
                                 "' ended before the header was complete.");
    }
}

[[nodiscard]] DdsFormat format_from_dx10(std::uint32_t dxgi_format)
{
    switch (dxgi_format) {
    case dxgi_format_bc1_unorm:
    case dxgi_format_bc1_unorm_srgb:
        return DdsFormat::bc1_rgba;
    case dxgi_format_bc2_unorm:
    case dxgi_format_bc2_unorm_srgb:
        return DdsFormat::bc2_rgba;
    case dxgi_format_bc3_unorm:
    case dxgi_format_bc3_unorm_srgb:
        return DdsFormat::bc3_rgba;
    case dxgi_format_bc4_unorm:
        return DdsFormat::bc4_unorm;
    case dxgi_format_bc4_snorm:
        return DdsFormat::bc4_snorm;
    case dxgi_format_bc5_unorm:
        return DdsFormat::bc5_unorm;
    case dxgi_format_bc5_snorm:
        return DdsFormat::bc5_snorm;
    case dxgi_format_bc6h_uf16:
        return DdsFormat::bc6h_ufloat;
    case dxgi_format_bc6h_sf16:
        return DdsFormat::bc6h_sfloat;
    case dxgi_format_bc7_unorm:
    case dxgi_format_bc7_unorm_srgb:
        return DdsFormat::bc7_rgba;
    default:
        throw std::runtime_error("DDS uses an unsupported DXGI BC format.");
    }
}

[[nodiscard]] DdsFormat format_from_header(const DdsHeader& header,
                                           const DdsHeaderDx10& header10)
{
    if ((header.pixel_format.flags & dds_fourcc_flag) == 0U) {
        throw std::runtime_error("DDS is not block-compressed.");
    }

    switch (header.pixel_format.four_cc) {
    case four_cc("DXT1"):
        return DdsFormat::bc1_rgba;
    case four_cc("DXT3"):
        return DdsFormat::bc2_rgba;
    case four_cc("DXT5"):
        return DdsFormat::bc3_rgba;
    case four_cc("ATI1"):
        return DdsFormat::bc4_unorm;
    case four_cc("ATI2"):
        return DdsFormat::bc5_unorm;
    case four_cc("DX10"):
        return format_from_dx10(header10.dxgi_format);
    default:
        throw std::runtime_error("DDS uses an unsupported FourCC format.");
    }
}

[[nodiscard]] std::size_t block_size(DdsFormat format) noexcept
{
    switch (format) {
    case DdsFormat::bc1_rgba:
    case DdsFormat::bc4_unorm:
    case DdsFormat::bc4_snorm:
        return 8U;
    case DdsFormat::bc2_rgba:
    case DdsFormat::bc3_rgba:
    case DdsFormat::bc5_unorm:
    case DdsFormat::bc5_snorm:
    case DdsFormat::bc6h_ufloat:
    case DdsFormat::bc6h_sfloat:
    case DdsFormat::bc7_rgba:
        return 16U;
    }
    return 16U;
}

[[nodiscard]] std::size_t mip_byte_size(std::uint32_t width,
                                        std::uint32_t height,
                                        DdsFormat format) noexcept
{
    const auto blocks_x = (std::max(width, 1U) + 3U) / 4U;
    const auto blocks_y = (std::max(height, 1U) + 3U) / 4U;
    return static_cast<std::size_t>(blocks_x) *
           static_cast<std::size_t>(blocks_y) * block_size(format);
}

} // namespace

bool is_dds_image_path(const std::filesystem::path& path)
{
    auto extension = path_utf8(path.extension());
    std::ranges::transform(extension, extension.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return extension == ".dds";
}

std::filesystem::path dds_sidecar_path(const std::filesystem::path& source_path)
{
    auto sidecar = source_path;
    sidecar.replace_extension(".dds");
    return sidecar;
}

DdsImageData load_dds_image(const std::filesystem::path& path)
{
    const std::string filename = path_utf8(path);
    std::ifstream file{path, std::ios::binary};
    if (!file.is_open()) {
        throw std::runtime_error("Failed to open DDS image '" + filename +
                                 "'.");
    }

    std::uint32_t magic = 0U;
    read_exact(file, magic, filename);
    if (magic != dds_magic) {
        throw std::runtime_error("Image '" + filename + "' is not a DDS file.");
    }

    DdsHeader header{};
    read_exact(file, header, filename);
    if (header.size != dds_header_size ||
        header.pixel_format.size != dds_pixel_format_size) {
        throw std::runtime_error("DDS '" + filename +
                                 "' has an invalid header size.");
    }
    if (header.width == 0U || header.height == 0U) {
        throw std::runtime_error("DDS '" + filename +
                                 "' has invalid dimensions.");
    }
    if ((header.caps2 & (dds_caps2_cubemap | dds_caps2_volume)) != 0U) {
        throw std::runtime_error("DDS '" + filename + "' is not a 2D texture.");
    }

    DdsHeaderDx10 header10{};
    if (header.pixel_format.four_cc == four_cc("DX10")) {
        read_exact(file, header10, filename);
        if (header10.resource_dimension != dds_dimension_texture2d ||
            header10.array_size != 1U) {
            throw std::runtime_error("DDS '" + filename +
                                     "' is not a 2D single-layer texture.");
        }
    }

    const DdsFormat format = format_from_header(header, header10);
    const std::uint32_t mip_levels = std::max(header.mip_map_count, 1U);

    std::vector<DdsMipData> mips{};
    mips.reserve(mip_levels);
    std::size_t total_size = 0U;
    auto mip_width = header.width;
    auto mip_height = header.height;
    for (std::uint32_t level = 0; level < mip_levels; ++level) {
        const auto size = mip_byte_size(mip_width, mip_height, format);
        mips.push_back(DdsMipData{
            .width = std::max(mip_width, 1U),
            .height = std::max(mip_height, 1U),
            .offset = total_size,
            .size = size,
        });
        total_size += size;
        mip_width = std::max(mip_width / 2U, 1U);
        mip_height = std::max(mip_height / 2U, 1U);
    }

    std::vector<std::byte> pixels(total_size);
    file.read(reinterpret_cast<char*>(pixels.data()),
              static_cast<std::streamsize>(pixels.size()));
    if (static_cast<std::size_t>(file.gcount()) != pixels.size()) {
        throw std::runtime_error("DDS '" + filename +
                                 "' ended before all mip data was read.");
    }

    char extra = 0;
    if (file.read(&extra, 1)) {
        throw std::runtime_error("DDS '" + filename +
                                 "' has unexpected trailing data.");
    }

    return DdsImageData{
        .width = header.width,
        .height = header.height,
        .format = format,
        .mips = std::move(mips),
        .pixels = std::move(pixels),
    };
}

} // namespace lg::assets
