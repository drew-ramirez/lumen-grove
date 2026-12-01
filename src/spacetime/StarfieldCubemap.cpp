#include "spacetime/StarfieldCubemap.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <stdexcept>

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace lg::spacetime {
namespace {

constexpr double pi = 3.14159265358979323846;
constexpr double two_pi = 6.28318530717958647692;
constexpr const char* starfield_magic = "LG_STARFIELD_CUBEMAP";

[[nodiscard]] float fract(float value) noexcept
{
    return value - std::floor(value);
}

[[nodiscard]] float hash11(float value) noexcept
{
    return fract(std::sin(value * 127.1F + 311.7F) * 43758.5453F);
}

[[nodiscard]] float hash21(glm::vec2 value, std::uint32_t seed) noexcept
{
    const float x = glm::dot(value, glm::vec2{127.1F, 311.7F}) +
                    static_cast<float>(seed) * 17.17F;
    return hash11(x);
}

[[nodiscard]] glm::vec3 cubemap_direction(std::uint32_t face,
                                          std::uint32_t x,
                                          std::uint32_t y,
                                          std::uint32_t size) noexcept
{
    const float u =
        (static_cast<float>(x) + 0.5F) / static_cast<float>(size) * 2.0F - 1.0F;
    const float v =
        (static_cast<float>(y) + 0.5F) / static_cast<float>(size) * 2.0F - 1.0F;
    switch (face) {
    case 0U:
        return glm::normalize(glm::vec3{1.0F, -v, -u});
    case 1U:
        return glm::normalize(glm::vec3{-1.0F, -v, u});
    case 2U:
        return glm::normalize(glm::vec3{u, 1.0F, v});
    case 3U:
        return glm::normalize(glm::vec3{u, -1.0F, -v});
    case 4U:
        return glm::normalize(glm::vec3{u, -v, 1.0F});
    default:
        return glm::normalize(glm::vec3{-u, -v, -1.0F});
    }
}

[[nodiscard]] glm::vec3 blackbody_tint(float t) noexcept
{
    t = std::clamp(t, 0.0F, 1.0F);
    const glm::vec3 cool{0.55F, 0.68F, 1.0F};
    const glm::vec3 neutral{1.0F, 0.92F, 0.76F};
    const glm::vec3 hot{1.0F, 0.78F, 0.52F};
    return t < 0.55F ? cool * (1.0F - t / 0.55F) + neutral * (t / 0.55F)
                     : neutral * (1.0F - (t - 0.55F) / 0.45F) +
                           hot * ((t - 0.55F) / 0.45F);
}

[[nodiscard]] StarfieldPixel
sample_starfield(glm::vec3 direction,
                 const StarfieldCubemapMetadata& metadata) noexcept
{
    direction = glm::normalize(direction);
    const float lon = static_cast<float>(std::atan2(direction.z, direction.x));
    const float lat =
        static_cast<float>(std::asin(std::clamp(direction.y, -1.0F, 1.0F)));
    const glm::vec2 uv{lon / static_cast<float>(two_pi) + 0.5F,
                       lat / static_cast<float>(pi) + 0.5F};

    const float arm = std::sin(uv.x * 18.0F + std::sin(uv.x * 5.0F) * 1.7F);
    const float band_center = 0.48F + arm * 0.035F;
    const float band_distance = std::abs(uv.y - band_center);
    const float galaxy = std::exp(-band_distance * 18.0F);
    const float dust =
        0.65F + 0.35F * hash21(glm::floor(uv * glm::vec2{64.0F, 16.0F}),
                               metadata.seed + 29U);
    glm::vec3 color{0.0025F, 0.0042F, 0.009F};
    color += galaxy * dust * glm::vec3{0.13F, 0.105F, 0.082F};
    color += std::pow(galaxy, 3.0F) * glm::vec3{0.20F, 0.13F, 0.09F};

    const glm::vec2 grid = uv * glm::vec2{240.0F, 120.0F};
    const glm::vec2 cell = glm::floor(grid);
    for (int oy = -1; oy <= 1; ++oy) {
        for (int ox = -1; ox <= 1; ++ox) {
            const glm::vec2 neighbor = cell + glm::vec2{static_cast<float>(ox),
                                                        static_cast<float>(oy)};
            const float density = hash21(neighbor, metadata.seed);
            if (density < 0.955F) {
                continue;
            }
            const glm::vec2 center{
                hash21(neighbor + glm::vec2{5.1F, 0.7F}, metadata.seed),
                hash21(neighbor + glm::vec2{1.3F, 9.2F}, metadata.seed),
            };
            const glm::vec2 delta = grid - (neighbor + center);
            const float radius =
                0.15F + hash21(neighbor + 4.0F, metadata.seed) * 0.38F;
            const float star = std::exp(-glm::dot(delta, delta) /
                                        std::max(radius * radius, 0.001F));
            const float magnitude = std::pow((density - 0.955F) / 0.045F, 5.0F);
            const float temperature = hash21(neighbor + 11.0F, metadata.seed);
            color +=
                blackbody_tint(temperature) * star * (0.75F + magnitude * 9.5F);
        }
    }

    color *= std::max(metadata.exposure, 0.0F) * 1.65F;
    return StarfieldPixel{.r = color.r, .g = color.g, .b = color.b, .a = 1.0F};
}

[[nodiscard]] std::size_t
pixel_count(const StarfieldCubemapMetadata& metadata) noexcept
{
    return static_cast<std::size_t>(metadata.face_size) * metadata.face_size *
           starfield_cubemap_faces;
}

} // namespace

std::vector<std::string>
validate_starfield_cubemap_metadata(const StarfieldCubemapMetadata& metadata)
{
    std::vector<std::string> diagnostics{};
    if (metadata.version != starfield_cubemap_version) {
        diagnostics.emplace_back("version mismatch");
    }
    if (metadata.face_size == 0U || metadata.face_size > 4096U) {
        diagnostics.emplace_back("face size is invalid");
    }
    if (!std::isfinite(metadata.exposure) || metadata.exposure <= 0.0F) {
        diagnostics.emplace_back("exposure must be finite and positive");
    }
    return diagnostics;
}

std::vector<std::string>
validate_starfield_cubemap(const StarfieldCubemap& cubemap)
{
    auto diagnostics = validate_starfield_cubemap_metadata(cubemap.metadata);
    if (cubemap.pixels.size() != pixel_count(cubemap.metadata)) {
        diagnostics.emplace_back("pixel count does not match metadata");
    }
    for (const auto& pixel : cubemap.pixels) {
        if (!starfield_pixel_is_finite(pixel)) {
            diagnostics.emplace_back("cubemap contains a non-finite pixel");
            break;
        }
    }
    return diagnostics;
}

bool starfield_pixel_is_finite(const StarfieldPixel& pixel) noexcept
{
    return std::isfinite(pixel.r) && std::isfinite(pixel.g) &&
           std::isfinite(pixel.b) && std::isfinite(pixel.a);
}

StarfieldCubemap
bake_starfield_cubemap(const StarfieldCubemapMetadata& metadata)
{
    const auto diagnostics = validate_starfield_cubemap_metadata(metadata);
    if (!diagnostics.empty()) {
        throw std::invalid_argument("Invalid starfield cubemap metadata: " +
                                    diagnostics.front());
    }

    StarfieldCubemap cubemap{.metadata = metadata};
    cubemap.pixels.resize(pixel_count(metadata));
    std::size_t index = 0;
    for (std::uint32_t face = 0; face < starfield_cubemap_faces; ++face) {
        for (std::uint32_t y = 0; y < metadata.face_size; ++y) {
            for (std::uint32_t x = 0; x < metadata.face_size; ++x) {
                cubemap.pixels[index++] = sample_starfield(
                    cubemap_direction(face, x, y, metadata.face_size),
                    metadata);
            }
        }
    }
    return cubemap;
}

float starfield_cubemap_max_luminance(const StarfieldCubemap& cubemap) noexcept
{
    float result = 0.0F;
    for (const auto& pixel : cubemap.pixels) {
        result = std::max(
            result, pixel.r * 0.2126F + pixel.g * 0.7152F + pixel.b * 0.0722F);
    }
    return result;
}

void write_starfield_cubemap(const StarfieldCubemap& cubemap,
                             const std::filesystem::path& path)
{
    const auto diagnostics = validate_starfield_cubemap(cubemap);
    if (!diagnostics.empty()) {
        throw std::invalid_argument("Invalid starfield cubemap: " +
                                    diagnostics.front());
    }

    std::ofstream file{path};
    if (!file) {
        throw std::runtime_error("Failed to write starfield cubemap: " +
                                 path.string());
    }
    file << starfield_magic << ' ' << starfield_cubemap_version << '\n';
    file << cubemap.metadata.face_size << ' ' << cubemap.metadata.seed << ' '
         << std::setprecision(std::numeric_limits<float>::max_digits10)
         << cubemap.metadata.exposure << '\n';
    for (const auto& pixel : cubemap.pixels) {
        file << pixel.r << ' ' << pixel.g << ' ' << pixel.b << ' ' << pixel.a
             << '\n';
    }
}

StarfieldCubemap read_starfield_cubemap(const std::filesystem::path& path)
{
    std::ifstream file{path};
    if (!file) {
        throw std::runtime_error("Failed to read starfield cubemap: " +
                                 path.string());
    }

    std::string magic{};
    std::uint32_t file_version = 0U;
    file >> magic >> file_version;
    if (magic != starfield_magic || file_version != starfield_cubemap_version) {
        throw std::runtime_error("Invalid starfield cubemap header: " +
                                 path.string());
    }

    StarfieldCubemap cubemap{};
    cubemap.metadata.version = file_version;
    file >> cubemap.metadata.face_size >> cubemap.metadata.seed >>
        cubemap.metadata.exposure;
    const auto metadata_diagnostics =
        validate_starfield_cubemap_metadata(cubemap.metadata);
    if (!metadata_diagnostics.empty()) {
        throw std::runtime_error("Invalid starfield cubemap metadata: " +
                                 metadata_diagnostics.front());
    }
    cubemap.pixels.resize(pixel_count(cubemap.metadata));
    for (auto& pixel : cubemap.pixels) {
        file >> pixel.r >> pixel.g >> pixel.b >> pixel.a;
        if (!file || !starfield_pixel_is_finite(pixel)) {
            throw std::runtime_error("Invalid starfield cubemap pixel data: " +
                                     path.string());
        }
    }
    return cubemap;
}

} // namespace lg::spacetime