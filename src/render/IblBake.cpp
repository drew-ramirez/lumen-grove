#include "render/IblBake.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <span>
#include <stdexcept>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace lg::render {
namespace {

constexpr std::uint32_t sample_count = 256;

struct CubeFace {
    glm::vec3 normal;
    glm::vec3 right;
    glm::vec3 down;
};

constexpr std::array<CubeFace, assets::cubemap_face_count> faces{{
    {{1, 0, 0}, {0, 0, -1}, {0, -1, 0}},
    {{-1, 0, 0}, {0, 0, 1}, {0, -1, 0}},
    {{0, 1, 0}, {1, 0, 0}, {0, 0, 1}},
    {{0, -1, 0}, {1, 0, 0}, {0, 0, -1}},
    {{0, 0, 1}, {1, 0, 0}, {0, -1, 0}},
    {{0, 0, -1}, {-1, 0, 0}, {0, -1, 0}},
}};

[[nodiscard]] float srgb_to_linear(std::byte channel)
{
    const float encoded =
        static_cast<float>(std::to_integer<int>(channel)) / 255.0F;
    return encoded <= 0.04045F ? encoded / 12.92F
                               : std::pow((encoded + 0.055F) / 1.055F, 2.4F);
}

[[nodiscard]] LinearCubemapLevel decode(const assets::CubemapImageData& source)
{
    if (source.size <= 0 || source.channels != 4) {
        throw std::invalid_argument("IBL requires a nonempty RGBA cubemap.");
    }
    const auto size = static_cast<std::uint32_t>(source.size);
    const auto face_texels = static_cast<std::size_t>(size) * size;
    LinearCubemapLevel linear{.size = size};
    linear.texels.reserve(faces.size() * face_texels);
    for (const auto& face : source.faces) {
        if (face.width != source.size || face.height != source.size ||
            face.channels != 4 || face.pixels.size() != face_texels * 4) {
            throw std::invalid_argument(
                "IBL cubemap faces have inconsistent sizes.");
        }
        for (std::size_t offset = 0; offset < face.pixels.size(); offset += 4) {
            linear.texels.emplace_back(srgb_to_linear(face.pixels[offset]),
                                       srgb_to_linear(face.pixels[offset + 1]),
                                       srgb_to_linear(face.pixels[offset + 2]));
        }
    }
    return linear;
}

[[nodiscard]] glm::vec3
cube_direction(std::size_t face, float x, float y, float size)
{
    const auto& axes = faces[face];
    return axes.normal + (2.0F * (x + 0.5F) / size - 1.0F) * axes.right +
           (2.0F * (y + 0.5F) / size - 1.0F) * axes.down;
}

struct CubeCoordinate {
    std::size_t face;
    glm::vec2 pixel;
};

[[nodiscard]] CubeCoordinate cube_coordinate(glm::vec3 direction, float size)
{
    const auto magnitude = glm::abs(direction);
    const std::size_t axis =
        magnitude.x >= magnitude.y && magnitude.x >= magnitude.z
            ? 0
            : (magnitude.y >= magnitude.z ? 1 : 2);
    const auto index = static_cast<glm::length_t>(axis);
    const std::size_t face = 2 * axis + (direction[index] < 0.0F ? 1 : 0);
    const auto& axes = faces[face];
    const glm::vec2 uv{glm::dot(direction, axes.right),
                       glm::dot(direction, axes.down)};
    return {face, (uv / magnitude[index] + 1.0F) * (0.5F * size) - 0.5F};
}

[[nodiscard]] glm::vec3
tap(const LinearCubemapLevel& image, std::size_t face, int x, int y)
{
    const auto count = static_cast<int>(image.size);
    if (x < 0 || y < 0 || x >= count || y >= count) {
        const float size = static_cast<float>(image.size);
        const auto adjacent = cube_coordinate(
            cube_direction(
                face, static_cast<float>(x), static_cast<float>(y), size),
            size);
        face = adjacent.face;
        x = std::clamp(
            static_cast<int>(std::round(adjacent.pixel.x)), 0, count - 1);
        y = std::clamp(
            static_cast<int>(std::round(adjacent.pixel.y)), 0, count - 1);
    }
    return image
        .texels[(face * image.size + static_cast<std::size_t>(y)) * image.size +
                static_cast<std::size_t>(x)];
}

[[nodiscard]] glm::vec3 sample_cube(const LinearCubemapLevel& image,
                                    glm::vec3 direction)
{
    const auto coordinate =
        cube_coordinate(direction, static_cast<float>(image.size));
    const auto origin = glm::floor(coordinate.pixel);
    const auto fraction = coordinate.pixel - origin;
    const auto x = static_cast<int>(origin.x);
    const auto y = static_cast<int>(origin.y);
    const auto face = coordinate.face;
    return glm::mix(glm::mix(tap(image, face, x, y),
                             tap(image, face, x + 1, y),
                             fraction.x),
                    glm::mix(tap(image, face, x, y + 1),
                             tap(image, face, x + 1, y + 1),
                             fraction.x),
                    fraction.y);
}

[[nodiscard]] float radical_inverse(std::uint32_t index)
{
    index = (index << 16U) | (index >> 16U);
    index = ((index & 0x55555555U) << 1U) | ((index & 0xAAAAAAAAU) >> 1U);
    index = ((index & 0x33333333U) << 2U) | ((index & 0xCCCCCCCCU) >> 2U);
    index = ((index & 0x0F0F0F0FU) << 4U) | ((index & 0xF0F0F0F0U) >> 4U);
    index = ((index & 0x00FF00FFU) << 8U) | ((index & 0xFF00FF00U) >> 8U);
    return static_cast<float>(index) * 0x1p-32F;
}

template <typename Elevation>
[[nodiscard]] std::array<glm::vec3, sample_count>
hemisphere(Elevation elevation)
{
    std::array<glm::vec3, sample_count> samples{};
    for (std::uint32_t i = 0; i < sample_count; ++i) {
        const float angle = 2.0F * std::numbers::pi_v<float> *
                            static_cast<float>(i) /
                            static_cast<float>(sample_count);
        const float z = elevation(radical_inverse(i));
        const float radius = std::sqrt(std::max(1.0F - z * z, 0.0F));
        samples[i] = {radius * std::cos(angle), radius * std::sin(angle), z};
    }
    return samples;
}

[[nodiscard]] auto ggx_half_vectors(float alpha_squared)
{
    return hemisphere([alpha_squared](float u) {
        return std::sqrt((1.0F - u) / (1.0F + (alpha_squared - 1.0F) * u));
    });
}

template <typename SampleLighting>
[[nodiscard]] LinearCubemapLevel bake_cube(std::uint32_t size,
                                           SampleLighting lighting)
{
    LinearCubemapLevel result{.size = size};
    result.texels.reserve(faces.size() * size * size);
    for (std::size_t face = 0; face < faces.size(); ++face) {
        for (std::uint32_t y = 0; y < size; ++y) {
            for (std::uint32_t x = 0; x < size; ++x) {
                const auto normal =
                    glm::normalize(cube_direction(face,
                                                  static_cast<float>(x),
                                                  static_cast<float>(y),
                                                  static_cast<float>(size)));
                result.texels.push_back(lighting(normal));
            }
        }
    }
    return result;
}

[[nodiscard]] glm::vec3 filter_cube(const LinearCubemapLevel& source,
                                    glm::vec3 normal,
                                    std::span<const glm::vec3> samples,
                                    bool specular)
{
    const glm::vec3 axis = std::abs(normal.z) < 0.99F
                               ? glm::vec3{0.0F, 0.0F, 1.0F}
                               : glm::vec3{0.0F, 1.0F, 0.0F};
    const auto tangent = glm::normalize(glm::cross(axis, normal));
    const auto bitangent = glm::cross(normal, tangent);
    glm::vec3 radiance{0.0F};
    float weight_sum = 0.0F;
    for (const auto& sample : samples) {
        if (sample.z > 0.0F) {
            const auto direction =
                tangent * sample.x + bitangent * sample.y + normal * sample.z;
            const float weight = specular ? sample.z : 1.0F;
            radiance += sample_cube(source, direction) * weight;
            weight_sum += weight;
        }
    }
    return radiance / weight_sum;
}

} // namespace

IblCubemaps bake_ibl_cubemaps(const assets::CubemapImageData& srgb_cubemap)
{
    const auto source = decode(srgb_cubemap);
    const auto cosine_samples =
        hemisphere([](float u) { return std::sqrt(1.0F - u); });
    IblCubemaps result{
        .irradiance = bake_cube(ibl_irradiance_size,
                                [&](glm::vec3 normal) {
                                    return filter_cube(
                                        source, normal, cosine_samples, false);
                                }),
    };
    constexpr auto mip_count = std::bit_width(ibl_prefilter_size);
    result.prefiltered.reserve(mip_count);
    result.prefiltered.push_back(
        bake_cube(ibl_prefilter_size, [&](glm::vec3 direction) {
            return sample_cube(source, direction);
        }));
    for (std::uint32_t mip = 1; mip < mip_count; ++mip) {
        const float roughness =
            static_cast<float>(mip) / static_cast<float>(mip_count - 1);
        const float alpha = roughness * roughness;
        auto reflected_samples = ggx_half_vectors(alpha * alpha);
        for (auto& sample : reflected_samples) {
            sample = 2.0F * sample.z * sample - glm::vec3{0.0F, 0.0F, 1.0F};
        }
        result.prefiltered.push_back(
            bake_cube(ibl_prefilter_size >> mip, [&](glm::vec3 normal) {
                return filter_cube(source, normal, reflected_samples, true);
            }));
    }
    return result;
}

std::vector<glm::vec2> bake_ggx_brdf_lut(std::uint32_t size)
{
    if (size == 0) {
        throw std::invalid_argument(
            "BRDF lookup texture size must be positive.");
    }
    std::vector<glm::vec2> texels;
    texels.reserve(static_cast<std::size_t>(size) * size);
    const auto dimension = static_cast<float>(size);
    for (std::uint32_t y = 0; y < size; ++y) {
        const float roughness = (static_cast<float>(y) + 0.5F) / dimension;
        const float alpha = roughness * roughness;
        const float alpha_squared = alpha * alpha;
        const auto half_vectors = ggx_half_vectors(alpha_squared);
        for (std::uint32_t x = 0; x < size; ++x) {
            const float ndotv = (static_cast<float>(x) + 0.5F) / dimension;
            const glm::vec3 view{std::sqrt(1.0F - ndotv * ndotv), 0.0F, ndotv};
            const float view_term = std::sqrt(
                alpha_squared + (1.0F - alpha_squared) * ndotv * ndotv);
            glm::vec2 response{0.0F};
            for (const auto& half_vector : half_vectors) {
                const float vdoth = glm::dot(view, half_vector);
                const float ndotl = 2.0F * vdoth * half_vector.z - ndotv;
                if (ndotl > 0.0F) {
                    const float light_term = std::sqrt(
                        alpha_squared + (1.0F - alpha_squared) * ndotl * ndotl);
                    const float visibility =
                        2.0F * ndotl * vdoth /
                        (half_vector.z *
                         (ndotl * view_term + ndotv * light_term));
                    const float one_minus_cos =
                        1.0F - std::clamp(vdoth, 0.0F, 1.0F);
                    const float squared = one_minus_cos * one_minus_cos;
                    const float fresnel = squared * squared * one_minus_cos;
                    response += visibility * glm::vec2{1.0F - fresnel, fresnel};
                }
            }
            texels.push_back(glm::clamp(
                response / static_cast<float>(sample_count), 0.0F, 1.0F));
        }
    }
    return texels;
}

} // namespace lg::render
