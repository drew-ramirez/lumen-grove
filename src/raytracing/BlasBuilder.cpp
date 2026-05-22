#include "raytracing/BlasBuilder.hpp"

#include "raytracing/RayTracingCapabilities.hpp"

#include <utility>

namespace lg::rt {
namespace {

void add_error(BlasMeshInputCheck& check, std::string error)
{
    check.valid = false;
    check.errors.push_back(std::move(error));
}

} // namespace

BlasMeshInput make_blas_mesh_input(render::MeshHandle mesh,
                                   VkDeviceAddress vertex_address,
                                   VkDeviceAddress index_address,
                                   std::uint32_t vertex_count,
                                   std::uint32_t index_count,
                                   std::uint32_t vertex_stride,
                                   bool opaque) noexcept
{
    return BlasMeshInput{
        .mesh = mesh,
        .vertex_address = vertex_address,
        .index_address = index_address,
        .vertex_stride = vertex_stride,
        .vertex_count = vertex_count,
        .index_count = index_count,
        .triangle_count = index_count / 3U,
        .opaque = opaque,
    };
}

BlasMeshInputCheck validate_blas_mesh_input(const BlasMeshInput& input)
{
    BlasMeshInputCheck check{};
    if (!input.mesh) {
        add_error(check, "BLAS mesh handle is invalid");
    }
    if (input.vertex_address == 0U) {
        add_error(check, "BLAS vertex buffer address is zero");
    }
    if (input.index_address == 0U) {
        add_error(check, "BLAS index buffer address is zero");
    }
    if (input.vertex_stride == 0U) {
        add_error(check, "BLAS vertex stride is zero");
    }
    if (input.vertex_count == 0U) {
        add_error(check, "BLAS vertex count is zero");
    }
    if (input.index_count == 0U || (input.index_count % 3U) != 0U) {
        add_error(check, "BLAS index count must be a nonzero triangle list");
    }
    if (input.triangle_count != input.index_count / 3U) {
        add_error(check, "BLAS triangle count does not match index count");
    }
    return check;
}

StaticBlasBuildPlan
plan_static_blas_build(const RayTracingCapabilities& capabilities,
                       const BlasMeshInput& input)
{
    if (!supports_acceleration_structures(capabilities)) {
        return StaticBlasBuildPlan{
            .should_build = false,
            .skip_reason = "acceleration structures unavailable",
        };
    }

    const auto input_check = validate_blas_mesh_input(input);
    if (!input_check.valid) {
        return StaticBlasBuildPlan{
            .should_build = false,
            .skip_reason = input_check.errors.front(),
        };
    }

    return StaticBlasBuildPlan{
        .should_build = true,
        .triangle_count = input.triangle_count,
        .opaque = input.opaque,
    };
}

} // namespace lg::rt
