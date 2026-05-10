#include "render/ShadowConfig.hpp"

#include <algorithm>

namespace lg::render {

std::uint32_t clamp_shadow_resolution(std::uint32_t resolution) noexcept
{
    return std::clamp(resolution, min_shadow_resolution, max_shadow_resolution);
}

} // namespace lg::render
