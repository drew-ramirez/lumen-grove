#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace lg::spacetime {

inline constexpr std::uint32_t starfield_cubemap_version = 1U;
inline constexpr std::uint32_t starfield_cubemap_faces = 6U;

struct StarfieldCubemapMetadata {
    std::uint32_t version{starfield_cubemap_version};
    std::uint32_t face_size{0U};
    std::uint32_t seed{1U};
    float exposure{1.0F};
};

struct StarfieldPixel {
    float r{0.0F};
    float g{0.0F};
    float b{0.0F};
    float a{1.0F};

    [[nodiscard]] bool
    operator==(const StarfieldPixel&) const noexcept = default;
};

struct StarfieldCubemap {
    StarfieldCubemapMetadata metadata{};
    std::vector<StarfieldPixel> pixels{};
};

[[nodiscard]] std::vector<std::string>
validate_starfield_cubemap_metadata(const StarfieldCubemapMetadata& metadata);
[[nodiscard]] std::vector<std::string>
validate_starfield_cubemap(const StarfieldCubemap& cubemap);
[[nodiscard]] bool
starfield_pixel_is_finite(const StarfieldPixel& pixel) noexcept;
[[nodiscard]] StarfieldCubemap
bake_starfield_cubemap(const StarfieldCubemapMetadata& metadata);
[[nodiscard]] float
starfield_cubemap_max_luminance(const StarfieldCubemap& cubemap) noexcept;
void write_starfield_cubemap(const StarfieldCubemap& cubemap,
                             const std::filesystem::path& path);
[[nodiscard]] StarfieldCubemap
read_starfield_cubemap(const std::filesystem::path& path);

} // namespace lg::spacetime