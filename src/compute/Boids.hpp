#pragma once

#include "compute/StorageBuffer.hpp"

#include <cstdint>
#include <span>

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace lg::compute {

struct BoidSettings {
    std::uint32_t boid_count{2048U};
    float neighbor_radius{1.25F};
    float separation_radius{0.35F};
    float max_speed{3.0F};
    float max_force{1.5F};
    float alignment_weight{0.7F};
    float cohesion_weight{0.45F};
    float separation_weight{1.2F};
    glm::vec3 bounds_min{-6.0F};
    glm::vec3 bounds_max{6.0F};
};

struct BoidAgent {
    glm::vec4 position{};
    glm::vec4 velocity{};
};

struct BoidReferenceStats {
    std::uint32_t neighbor_count{0U};
    std::uint32_t separation_count{0U};
    bool speed_clamped{false};
};

struct BoidReferenceResult {
    BoidAgent agent{};
    BoidReferenceStats stats{};
};

[[nodiscard]] BoidSettings clamp_boid_settings(BoidSettings settings) noexcept;
[[nodiscard]] StorageBufferDesc
make_boid_storage_desc(const BoidSettings& settings) noexcept;
[[nodiscard]] BoidReferenceResult
update_boid_reference(std::span<const BoidAgent> boids,
                      std::uint32_t index,
                      const BoidSettings& settings,
                      float dt) noexcept;

} // namespace lg::compute
