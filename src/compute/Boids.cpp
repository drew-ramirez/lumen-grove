#include "compute/Boids.hpp"

#include <algorithm>
#include <cmath>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace lg::compute {
namespace {

[[nodiscard]] glm::vec3 xyz(glm::vec4 value) noexcept
{
    return {value.x, value.y, value.z};
}

[[nodiscard]] glm::vec3 limit_vector(glm::vec3 value, float max_length) noexcept
{
    const float length = glm::length(value);
    if (length <= max_length || length <= 0.000001F) {
        return value;
    }
    return value * (max_length / length);
}

} // namespace

BoidSettings clamp_boid_settings(BoidSettings settings) noexcept
{
    settings.boid_count = std::clamp(settings.boid_count, 1U, 262144U);
    settings.neighbor_radius =
        std::clamp(settings.neighbor_radius, 0.01F, 16.0F);
    settings.separation_radius =
        std::clamp(settings.separation_radius, 0.01F, settings.neighbor_radius);
    settings.max_speed = std::clamp(settings.max_speed, 0.01F, 64.0F);
    settings.max_force = std::clamp(settings.max_force, 0.0F, 64.0F);
    settings.alignment_weight =
        std::clamp(settings.alignment_weight, 0.0F, 8.0F);
    settings.cohesion_weight = std::clamp(settings.cohesion_weight, 0.0F, 8.0F);
    settings.separation_weight =
        std::clamp(settings.separation_weight, 0.0F, 16.0F);
    const auto original_min = settings.bounds_min;
    const auto original_max = settings.bounds_max;
    settings.bounds_min = glm::min(original_min, original_max);
    settings.bounds_max = glm::max(glm::max(original_min, original_max),
                                   settings.bounds_min + glm::vec3{0.01F});
    return settings;
}

BoidRenderSettings
clamp_boid_render_settings(BoidRenderSettings settings) noexcept
{
    settings.size_scale = std::clamp(settings.size_scale, 0.001F, 0.25F);
    settings.world_scale = std::clamp(settings.world_scale, 0.1F, 128.0F);
    return settings;
}

StorageBufferDesc make_boid_storage_desc(const BoidSettings& settings) noexcept
{
    const auto clamped = clamp_boid_settings(settings);
    return make_storage_buffer_desc(sizeof(BoidAgent), clamped.boid_count);
}

BoidRenderStats
make_boid_render_stats(const BoidSettings& settings,
                       const BoidRenderSettings& render_settings) noexcept
{
    const auto clamped = clamp_boid_settings(settings);
    const auto render = clamp_boid_render_settings(render_settings);
    return BoidRenderStats{
        .boid_count = clamped.boid_count,
        .billboard_vertex_count = clamped.boid_count * 6U,
        .world_scale = render.world_scale,
        .size_scale = render.size_scale,
        .render_enabled = render.enabled,
    };
}

BoidReferenceResult update_boid_reference(std::span<const BoidAgent> boids,
                                          std::uint32_t index,
                                          const BoidSettings& settings,
                                          float dt) noexcept
{
    const auto clamped = clamp_boid_settings(settings);
    if (boids.empty()) {
        return {};
    }

    const auto self_index = std::min<std::uint32_t>(
        index, static_cast<std::uint32_t>(boids.size() - 1U));
    auto self = boids[self_index];
    const auto position = xyz(self.position);
    auto velocity = xyz(self.velocity);
    glm::vec3 alignment{};
    glm::vec3 cohesion{};
    glm::vec3 separation{};
    BoidReferenceStats stats{};

    for (std::uint32_t other_index = 0; other_index < boids.size();
         ++other_index) {
        if (other_index == self_index) {
            continue;
        }
        const auto other_position = xyz(boids[other_index].position);
        const auto delta = other_position - position;
        const float distance = glm::length(delta);
        if (distance <= 0.000001F || distance > clamped.neighbor_radius) {
            continue;
        }
        alignment += xyz(boids[other_index].velocity);
        cohesion += other_position;
        ++stats.neighbor_count;
        if (distance < clamped.separation_radius) {
            separation -= delta / distance;
            ++stats.separation_count;
        }
    }

    glm::vec3 acceleration{};
    if (stats.neighbor_count > 0U) {
        const float inv_count = 1.0F / static_cast<float>(stats.neighbor_count);
        alignment = limit_vector(alignment * inv_count, clamped.max_speed);
        cohesion = (cohesion * inv_count) - position;
        acceleration += alignment * clamped.alignment_weight;
        acceleration += cohesion * clamped.cohesion_weight;
    }
    if (stats.separation_count > 0U) {
        acceleration += separation * clamped.separation_weight;
    }

    acceleration = limit_vector(acceleration, clamped.max_force);
    velocity += acceleration * std::max(dt, 0.0F);
    const auto clamped_velocity = limit_vector(velocity, clamped.max_speed);
    stats.speed_clamped = glm::length(clamped_velocity) < glm::length(velocity);
    velocity = clamped_velocity;
    const auto next_position =
        glm::clamp(position + velocity * std::max(dt, 0.0F),
                   clamped.bounds_min,
                   clamped.bounds_max);

    self.position = {next_position.x, next_position.y, next_position.z, 1.0F};
    self.velocity = {velocity.x, velocity.y, velocity.z, 0.0F};
    return {.agent = self, .stats = stats};
}

} // namespace lg::compute
