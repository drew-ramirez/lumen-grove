#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace lg::rt {

enum class RayTracingMode {
    no_rt,
    ray_query_only,
    rt_pipeline,
    compute_path_tracing_only,
};

struct RayTracingExtensionSupport {
    bool acceleration_structure{false};
    bool ray_tracing_pipeline{false};
    bool ray_query{false};
    bool buffer_device_address{false};
    bool deferred_host_operations{false};
    bool spirv_1_4{false};
    bool shader_float_controls{false};
};

struct RayTracingFeatureSupport {
    bool acceleration_structure{false};
    bool ray_tracing_pipeline{false};
    bool ray_query{false};
    bool buffer_device_address{false};
};

struct RayTracingLimits {
    std::uint32_t shader_group_handle_size{0U};
    std::uint32_t shader_group_handle_alignment{0U};
    std::uint32_t shader_group_base_alignment{0U};
    std::uint32_t max_ray_recursion_depth{0U};
    std::uint32_t min_acceleration_structure_scratch_offset_alignment{0U};
};

struct RayTracingCapabilities {
    RayTracingExtensionSupport extensions{};
    RayTracingFeatureSupport features{};
    RayTracingLimits limits{};
    bool compute_path_tracer_available{true};
    bool force_disabled{false};
};

[[nodiscard]] bool supports_acceleration_structures(
    const RayTracingCapabilities& capabilities) noexcept;
[[nodiscard]] bool supports_ray_tracing_pipeline(
    const RayTracingCapabilities& capabilities) noexcept;
[[nodiscard]] bool
supports_ray_query(const RayTracingCapabilities& capabilities) noexcept;
[[nodiscard]] RayTracingMode
classify_ray_tracing_mode(const RayTracingCapabilities& capabilities) noexcept;
[[nodiscard]] std::vector<std::string>
missing_ray_tracing_pipeline_requirements(
    const RayTracingCapabilities& capabilities);
[[nodiscard]] std::string ray_tracing_mode_name(RayTracingMode mode);

} // namespace lg::rt
