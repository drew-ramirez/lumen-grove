#pragma once

#include "raytracing/RayTracingCapabilities.hpp"
#include "render/GpuScene.hpp"
#include "render/Handle.hpp"

#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <vector>

#include <volk.h>

namespace lg::rt {

inline constexpr std::uint32_t invalid_blas_index{
    std::numeric_limits<std::uint32_t>::max()};

struct TlasInstanceInput {
    render::MeshHandle mesh{};
    std::uint32_t blas_index{invalid_blas_index};
    std::uint32_t instance_custom_index{0U};
    std::uint32_t material_index{0U};
    std::uint32_t object_id{0U};
    std::uint32_t hit_group_offset{0U};
    std::uint32_t mask{0xFFU};
    VkTransformMatrixKHR transform{};
};

struct TlasInstanceInputCheck {
    bool valid{true};
    std::vector<std::string> errors{};
};

struct TlasBuildPlan {
    bool should_build{false};
    std::string skip_reason{};
    std::uint32_t instance_count{0U};
    bool allow_refit{true};
};

[[nodiscard]] VkTransformMatrixKHR
vk_transform_from_mat4(const glm::mat4& matrix) noexcept;
[[nodiscard]] TlasInstanceInput
make_tlas_instance_input(render::MeshHandle mesh,
                         std::uint32_t blas_index,
                         const render::GpuInstance& instance,
                         std::uint32_t hit_group_offset = 0U) noexcept;
[[nodiscard]] TlasInstanceInputCheck
validate_tlas_instance_input(const TlasInstanceInput& input);
[[nodiscard]] TlasBuildPlan
plan_tlas_build(const RayTracingCapabilities& capabilities,
                std::span<const TlasInstanceInput> instances);

} // namespace lg::rt
