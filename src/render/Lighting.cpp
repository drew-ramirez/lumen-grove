#include "render/Lighting.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace lg::render {
namespace {

[[nodiscard]] glm::vec3 normalized_or_default(glm::vec3 value,
                                              glm::vec3 fallback)
{
    if (glm::length(value) <= 0.0001F) {
        return fallback;
    }
    return glm::normalize(value);
}

[[nodiscard]] glm::vec3 clamp_color(glm::vec3 color)
{
    return glm::clamp(color, glm::vec3{0.0F}, glm::vec3{64.0F});
}

} // namespace

LightingGpuData
build_lighting_gpu_data(std::span<const DirectionalLight> directional_lights,
                        std::span<const PointLight> point_lights)
{
    LightingGpuData gpu_data{};

    const auto directional_count =
        std::min(directional_lights.size(),
                 static_cast<std::size_t>(max_directional_lights));
    const auto point_count = std::min(
        point_lights.size(), static_cast<std::size_t>(max_point_lights));

    for (std::size_t index = 0; index < directional_count; ++index) {
        const auto& light = directional_lights[index];
        const auto direction = normalized_or_default(
            light.direction, glm::vec3{0.0F, -1.0F, 0.0F});
        const auto intensity = std::max(light.intensity, 0.0F);
        gpu_data.directional_lights[index] = GpuDirectionalLight{
            .direction_intensity = {direction, intensity},
            .color = {clamp_color(light.color), 0.0F},
        };
    }

    for (std::size_t index = 0; index < point_count; ++index) {
        const auto& light = point_lights[index];
        gpu_data.point_lights[index] = GpuPointLight{
            .position_radius = {light.position, std::max(light.radius, 0.0F)},
            .color_intensity = {clamp_color(light.color),
                                std::max(light.intensity, 0.0F)},
        };
    }

    gpu_data.counts = glm::uvec4{
        static_cast<std::uint32_t>(directional_count),
        static_cast<std::uint32_t>(point_count),
        0,
        0,
    };
    return gpu_data;
}

assets::ImageData create_brdf_lut_image(std::uint32_t size)
{
    const auto clamped_size = std::clamp(size, 2U, 256U);
    constexpr int rgba_channels = 4;
    std::vector<std::byte> pixels(static_cast<std::size_t>(clamped_size) *
                                  static_cast<std::size_t>(clamped_size) *
                                  rgba_channels);

    for (std::uint32_t y = 0; y < clamped_size; ++y) {
        const float roughness =
            static_cast<float>(y) / static_cast<float>(clamped_size - 1U);
        for (std::uint32_t x = 0; x < clamped_size; ++x) {
            const float ndotv =
                static_cast<float>(x) / static_cast<float>(clamped_size - 1U);
            const float scale = 0.5F + 0.5F * ndotv * (1.0F - roughness * 0.5F);
            const float bias = (1.0F - scale) * (1.0F - roughness) * 0.25F;
            const auto offset =
                (static_cast<std::size_t>(y) * clamped_size + x) *
                rgba_channels;
            pixels[offset + 0U] = static_cast<std::byte>(
                std::clamp(static_cast<int>(scale * 255.0F), 0, 255));
            pixels[offset + 1U] = static_cast<std::byte>(
                std::clamp(static_cast<int>(bias * 255.0F), 0, 255));
            pixels[offset + 2U] = std::byte{0};
            pixels[offset + 3U] = std::byte{255};
        }
    }

    return assets::ImageData{
        .width = static_cast<int>(clamped_size),
        .height = static_cast<int>(clamped_size),
        .source_channels = rgba_channels,
        .channels = rgba_channels,
        .pixels = std::move(pixels),
    };
}

} // namespace lg::render
