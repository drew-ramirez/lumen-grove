#pragma once

#include <string>

namespace lg::compute {

struct GpuCullingSupport {
    bool compute_shader{false};
    bool storage_buffer{false};
    bool indirect_draw{false};
    bool synchronization2{false};
};

enum class GpuCullingMode {
    direct_draw,
    gpu_culling_indirect,
};

struct GpuCullingSelection {
    GpuCullingMode mode{GpuCullingMode::direct_draw};
    std::string reason{};
};

[[nodiscard]] bool supports_gpu_culling(const GpuCullingSupport& support);
[[nodiscard]] GpuCullingSelection
select_gpu_culling_mode(const GpuCullingSupport& support, bool requested);

} // namespace lg::compute
