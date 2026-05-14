#include "render/Bounds.hpp"

#include <algorithm>

#include <glm/geometric.hpp>
#include <glm/vec4.hpp>

namespace lg::render {

SphereBounds sphere_from_vec4(glm::vec4 packed) noexcept
{
    return SphereBounds{
        .center = {packed.x, packed.y, packed.z},
        .radius = packed.w,
    };
}

SphereBounds transform_bounds(SphereBounds local_bounds,
                              const glm::mat4& transform)
{
    const auto world_center = transform * glm::vec4{local_bounds.center, 1.0F};
    const float max_scale = std::max({glm::length(glm::vec3{transform[0]}),
                                      glm::length(glm::vec3{transform[1]}),
                                      glm::length(glm::vec3{transform[2]})});
    return SphereBounds{
        .center = glm::vec3{world_center},
        .radius = local_bounds.radius * max_scale,
    };
}

} // namespace lg::render
