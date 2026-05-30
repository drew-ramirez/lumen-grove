#include "scene/Scene.hpp"

#include "render/Mesh.hpp"
#include "scene/Transform.hpp"

#include <algorithm>
#include <cstdint>
#include <numbers>
#include <stdexcept>
#include <utility>

namespace lg::scene {
namespace {

[[nodiscard]] Transform transform_for(const Renderable& renderable,
                                      double elapsed_seconds)
{
    return Transform{
        .translation = renderable.position,
        .scale = renderable.scale,
        .rotation_axis = renderable.rotation_axis,
        .rotation_radians =
            static_cast<float>(elapsed_seconds) * renderable.rotation_speed,
    };
}

} // namespace

std::uint32_t Scene::add(Renderable renderable)
{
    renderables_.push_back(std::move(renderable));
    return static_cast<std::uint32_t>(renderables_.size() - 1U);
}

bool Scene::remove(std::string_view name)
{
    const auto original_size = renderables_.size();
    std::erase_if(renderables_, [name](const Renderable& renderable) {
        return renderable.name == name;
    });
    return renderables_.size() != original_size;
}

std::size_t Scene::renderable_count() const noexcept
{
    return renderables_.size();
}

std::span<const Renderable> Scene::renderables() const noexcept
{
    return renderables_;
}

void Scene::set_parent(std::uint32_t child, std::uint32_t parent)
{
    if (child >= renderables_.size() || parent >= renderables_.size()) {
        throw std::runtime_error("Scene parent relationship uses an invalid "
                                 "renderable index.");
    }
    if (child == parent) {
        throw std::runtime_error("Scene object cannot parent itself.");
    }
    for (auto cursor = renderables_[parent].parent; cursor;
         cursor = renderables_[*cursor].parent) {
        if (*cursor == child) {
            throw std::runtime_error(
                "Scene parent relationship would create a cycle.");
        }
    }
    renderables_[child].parent = parent;
}

void Scene::add_directional_light(DirectionalLight light)
{
    directional_lights_.push_back(light);
}

void Scene::add_point_light(PointLight light)
{
    point_lights_.push_back(light);
}

std::size_t Scene::directional_light_count() const noexcept
{
    return directional_lights_.size();
}

std::size_t Scene::point_light_count() const noexcept
{
    return point_lights_.size();
}

std::span<DirectionalLight> Scene::directional_lights() noexcept
{
    return directional_lights_;
}

std::span<const DirectionalLight> Scene::directional_lights() const noexcept
{
    return directional_lights_;
}

std::span<PointLight> Scene::point_lights() noexcept
{
    return point_lights_;
}

std::span<const PointLight> Scene::point_lights() const noexcept
{
    return point_lights_;
}

render::LightingGpuData Scene::lighting_gpu_data() const
{
    return render::build_lighting_gpu_data(directional_lights_, point_lights_);
}

std::vector<render::DrawPacket>
Scene::build_draw_packets(const MeshResolver& resolve_mesh,
                          double elapsed_seconds) const
{
    std::vector<render::DrawPacket> packets{};
    packets.reserve(renderables_.size());

    std::vector<const Renderable*> sorted{};
    sorted.reserve(renderables_.size());
    for (const auto& renderable : renderables_) {
        sorted.push_back(&renderable);
    }
    std::stable_sort(
        sorted.begin(), sorted.end(), [](const auto* left, const auto* right) {
            return left->sort_key < right->sort_key;
        });

    std::vector<glm::mat4> local_matrices{};
    local_matrices.reserve(renderables_.size());
    for (const auto& renderable : renderables_) {
        local_matrices.push_back(renderable.fixed_local_from_parent.value_or(
            local_matrix(transform_for(renderable, elapsed_seconds))));
    }

    std::vector<glm::mat4> world_matrices(renderables_.size(), glm::mat4{1.0F});
    std::vector<bool> resolved(renderables_.size(), false);
    const auto resolve_world = [&](auto&& self,
                                   std::uint32_t index) -> const glm::mat4& {
        if (resolved[index]) {
            return world_matrices[index];
        }
        const auto& renderable = renderables_[index];
        if (renderable.parent &&
            *renderable.parent <
                static_cast<std::uint32_t>(renderables_.size())) {
            world_matrices[index] =
                self(self, *renderable.parent) * local_matrices[index];
        } else {
            world_matrices[index] = local_matrices[index];
        }
        resolved[index] = true;
        return world_matrices[index];
    };

    for (const auto* renderable : sorted) {
        const auto index = static_cast<std::uint32_t>(
            static_cast<std::size_t>(renderable - renderables_.data()));
        packets.push_back(render::DrawPacket{
            .mesh_handle = renderable->mesh,
            .material_handle = renderable->material,
            .pipeline_handle = renderable->pipeline,
            .mesh = resolve_mesh(renderable->mesh),
            .model = resolve_world(resolve_world, index),
            .local_bounds_sphere = renderable->local_bounds_sphere,
            .sort_key = renderable->sort_key,
        });
    }
    return packets;
}

Scene create_demo_scene(const SceneMeshHandles& meshes)
{
    Scene scene{};
    constexpr int grid_width = 3;
    constexpr int grid_height = 3;
    std::uint32_t sort_key = 0;

    for (int z = 0; z < grid_height; ++z) {
        for (int x = 0; x < grid_width; ++x) {
            const float fx = static_cast<float>(x) -
                             static_cast<float>(grid_width - 1) * 0.5F;
            const float fz = static_cast<float>(z) -
                             static_cast<float>(grid_height - 1) * 0.5F;
            scene.add(Renderable{
                .name = "cube_" + std::to_string(z * grid_width + x),
                .mesh = meshes.cube,
                .position = {fx * 1.25F, -0.4F, fz * 1.25F - 1.0F},
                .scale = {0.36F, 0.36F, 0.36F},
                .rotation_axis = {0.2F + fx * 0.05F, 1.0F, 0.35F},
                .rotation_speed = 0.35F + static_cast<float>(x + z) * 0.03F,
                .sort_key = sort_key++,
            });
        }
    }

    scene.add(Renderable{
        .name = "simple_pyramid",
        .mesh = meshes.obj_model,
        .position = {0.0F, 0.55F, -1.2F},
        .scale = {0.95F, 0.95F, 0.95F},
        .rotation_axis = {0.0F, 1.0F, 0.0F},
        .rotation_speed = static_cast<float>(std::numbers::pi) * 0.1F,
        .sort_key = sort_key++,
    });

    scene.add_directional_light(DirectionalLight{
        .direction = {-0.35F, -0.85F, -0.4F},
        .intensity = 1.2F,
        .color = {1.0F, 0.96F, 0.86F},
    });
    scene.add_point_light(PointLight{
        .position = {-1.4F, 0.8F, 0.6F},
        .radius = 3.4F,
        .color = {0.35F, 0.6F, 1.0F},
        .intensity = 1.6F,
    });
    scene.add_point_light(PointLight{
        .position = {1.5F, 0.65F, -2.1F},
        .radius = 2.6F,
        .color = {1.0F, 0.45F, 0.25F},
        .intensity = 1.1F,
    });

    return scene;
}

} // namespace lg::scene
