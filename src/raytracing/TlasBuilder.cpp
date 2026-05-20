#include "raytracing/TlasBuilder.hpp"

#include <utility>

namespace lg::rt {
namespace {

void add_error(TlasInstanceInputCheck& check, std::string error)
{
    check.valid = false;
    check.errors.push_back(std::move(error));
}

} // namespace

VkTransformMatrixKHR vk_transform_from_mat4(const glm::mat4& matrix) noexcept
{
    VkTransformMatrixKHR transform{};
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 4; ++column) {
            transform.matrix[row][column] = matrix[column][row];
        }
    }
    return transform;
}

TlasInstanceInput
make_tlas_instance_input(render::MeshHandle mesh,
                         std::uint32_t blas_index,
                         const render::GpuInstance& instance,
                         std::uint32_t hit_group_offset) noexcept
{
    return TlasInstanceInput{
        .mesh = mesh,
        .blas_index = blas_index,
        .instance_custom_index = instance.object_id,
        .material_index = instance.material_index,
        .object_id = instance.object_id,
        .hit_group_offset = hit_group_offset,
        .mask = 0xFFU,
        .transform = vk_transform_from_mat4(instance.world_from_local),
    };
}

TlasInstanceInputCheck
validate_tlas_instance_input(const TlasInstanceInput& input)
{
    TlasInstanceInputCheck check{};
    if (!input.mesh) {
        add_error(check, "TLAS instance mesh handle is invalid");
    }
    if (input.blas_index == invalid_blas_index) {
        add_error(check, "TLAS instance BLAS index is invalid");
    }
    if (input.mask == 0U || input.mask > 0xFFU) {
        add_error(check,
                  "TLAS instance mask must fit an 8-bit visibility mask");
    }
    return check;
}

} // namespace lg::rt
