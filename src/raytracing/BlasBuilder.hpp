#pragma once

#include "raytracing/RayTracingCapabilities.hpp"
#include "render/Handle.hpp"

#include <cstdint>
#include <string>
#include <vector>

#include <volk.h>

namespace lg::rt {

struct BlasMeshInput {
    render::MeshHandle mesh{};
    VkDeviceAddress vertex_address{0U};
    VkDeviceAddress index_address{0U};
    std::uint32_t vertex_stride{0U};
    std::uint32_t vertex_count{0U};
    std::uint32_t index_count{0U};
    std::uint32_t triangle_count{0U};
    bool opaque{true};
};

struct BlasMeshInputCheck {
    bool valid{true};
    std::vector<std::string> errors{};
};

struct StaticBlasBuildPlan {
    bool should_build{false};
    std::string skip_reason{};
    std::uint32_t triangle_count{0U};
    VkBuildAccelerationStructureFlagsKHR build_flags{
        VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR};
    bool opaque{true};
};

[[nodiscard]] BlasMeshInput make_blas_mesh_input(render::MeshHandle mesh,
                                                 VkDeviceAddress vertex_address,
                                                 VkDeviceAddress index_address,
                                                 std::uint32_t vertex_count,
                                                 std::uint32_t index_count,
                                                 std::uint32_t vertex_stride,
                                                 bool opaque = true) noexcept;
[[nodiscard]] BlasMeshInputCheck
validate_blas_mesh_input(const BlasMeshInput& input);
[[nodiscard]] StaticBlasBuildPlan
plan_static_blas_build(const RayTracingCapabilities& capabilities,
                       const BlasMeshInput& input);

} // namespace lg::rt
