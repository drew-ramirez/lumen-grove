#include "scene/Scene.hpp"

#include "scene/Transform.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <numbers>
#include <numeric>
#include <stdexcept>
#include <utility>

namespace lg::scene {
namespace {

constexpr auto no_entity = render::invalid_handle_index;

[[nodiscard]] Transform transform_for(const Renderable& renderable,
                                      double elapsed_seconds)
{
    return Transform{
        .translation = renderable.position,
        .scale = renderable.scale,
        .rotation_axis = renderable.rotation_axis,
        .rotation_radians =
            static_cast<float>(elapsed_seconds) * renderable.rotation_speed,
        .orientation = renderable.orientation,
    };
}

} // namespace

EntityId SceneWorld::add(Renderable renderable)
{
    if (renderable.parent && dense_index(*renderable.parent) == no_entity) {
        throw std::runtime_error("Scene object references an invalid parent.");
    }

    const bool new_slot = first_free_ >= entities_.size();
    if (new_slot && entities_.size() == no_entity) {
        throw std::overflow_error("Scene entity slots are exhausted.");
    }
    const auto slot_index =
        new_slot ? static_cast<std::uint32_t>(entities_.size()) : first_free_;
    if (new_slot) {
        entities_.emplace_back();
    }

    auto& slot = entities_[slot_index];
    renderable.id = EntityId{slot_index, slot.generation};
    try {
        renderables_.push_back(std::move(renderable));
    } catch (...) {
        if (new_slot) {
            entities_.pop_back();
        }
        throw;
    }
    first_free_ = std::exchange(slot.next_free, no_entity);
    slot.dense_index = static_cast<std::uint32_t>(renderables_.size() - 1);
    return renderables_.back().id;
}

std::uint32_t SceneWorld::dense_index(EntityId id) const noexcept
{
    if (!id || id.index() >= entities_.size()) {
        return no_entity;
    }
    const auto& slot = entities_[id.index()];
    return slot.generation == id.generation() ? slot.dense_index : no_entity;
}

Renderable* SceneWorld::renderable(EntityId id) noexcept
{
    const auto index = dense_index(id);
    return index == no_entity ? nullptr : &renderables_[index];
}

const Renderable* SceneWorld::renderable(EntityId id) const noexcept
{
    const auto index = dense_index(id);
    return index == no_entity ? nullptr : &renderables_[index];
}

void SceneWorld::retire_slot(EntityId id) noexcept
{
    auto& slot = entities_[id.index()];
    slot.dense_index = no_entity;
    if (slot.generation != std::numeric_limits<std::uint32_t>::max()) {
        ++slot.generation;
        slot.next_free = std::exchange(first_free_, id.index());
    }
}

bool SceneWorld::remove(EntityId id) noexcept
{
    const auto index = dense_index(id);
    if (index == no_entity) {
        return false;
    }

    for (auto& renderable : renderables_) {
        if (renderable.parent == id) {
            renderable.parent.reset();
        }
    }
    if (index != renderables_.size() - 1) {
        renderables_[index] = std::move(renderables_.back());
        entities_[renderables_[index].id.index()].dense_index = index;
    }
    renderables_.pop_back();
    retire_slot(id);
    return true;
}

bool SceneWorld::remove(std::string_view name)
{
    const std::string target{name};
    const auto removed = std::erase_if(
        renderables_, [this, &target](const Renderable& renderable) {
            if (renderable.name != target) {
                return false;
            }
            retire_slot(renderable.id);
            return true;
        });
    if (removed == 0) {
        return false;
    }
    for (std::uint32_t index = 0; index < renderables_.size(); ++index) {
        auto& renderable = renderables_[index];
        entities_[renderable.id.index()].dense_index = index;
        if (renderable.parent && dense_index(*renderable.parent) == no_entity) {
            renderable.parent.reset();
        }
    }
    return true;
}

std::size_t SceneWorld::renderable_count() const noexcept
{
    return renderables_.size();
}

std::span<const Renderable> SceneWorld::renderables() const noexcept
{
    return renderables_;
}

void SceneWorld::bind_render_assets(EntityId id,
                                    render::MeshHandle mesh,
                                    render::MaterialHandle material,
                                    glm::vec4 local_bounds_sphere)
{
    const auto index = dense_index(id);
    if (index == no_entity) {
        throw std::runtime_error(
            "Scene render binding uses an invalid entity.");
    }
    auto& entity = renderables_[index];
    entity.mesh = mesh;
    entity.material = material;
    entity.local_bounds_sphere = local_bounds_sphere;
}

void SceneWorld::set_parent(EntityId child, std::optional<EntityId> parent)
{
    const auto child_index = dense_index(child);
    if (child_index == no_entity || (parent && !renderable(*parent))) {
        throw std::runtime_error(
            "Scene parent relationship uses an invalid entity.");
    }
    for (auto cursor = parent; cursor; cursor = renderable(*cursor)->parent) {
        if (*cursor == child) {
            throw std::runtime_error(
                "Scene parent relationship would create a cycle.");
        }
    }
    renderables_[child_index].parent = parent;
}

void SceneWorld::add_directional_light(DirectionalLight light)
{
    directional_lights_.push_back(light);
}

void SceneWorld::add_point_light(PointLight light)
{
    point_lights_.push_back(light);
}

std::size_t SceneWorld::directional_light_count() const noexcept
{
    return directional_lights_.size();
}

std::size_t SceneWorld::point_light_count() const noexcept
{
    return point_lights_.size();
}

std::span<DirectionalLight> SceneWorld::directional_lights() noexcept
{
    return directional_lights_;
}

std::span<const DirectionalLight>
SceneWorld::directional_lights() const noexcept
{
    return directional_lights_;
}

std::span<PointLight> SceneWorld::point_lights() noexcept
{
    return point_lights_;
}

std::span<const PointLight> SceneWorld::point_lights() const noexcept
{
    return point_lights_;
}

render::LightingGpuData SceneWorld::lighting_gpu_data() const
{
    return render::build_lighting_gpu_data(directional_lights_, point_lights_);
}

std::vector<glm::mat4>
SceneWorld::world_matrices(double elapsed_seconds,
                           std::span<const WorldTransform> overrides) const
{
    std::vector<glm::mat4> matrices(renderables_.size(), glm::mat4{1.0F});
    std::vector<bool> resolved(renderables_.size(), false);
    std::vector<std::uint32_t> ancestry{};

    for (const auto& transform : overrides) {
        const auto index = dense_index(transform.entity);
        if (index != no_entity) {
            matrices[index] = transform.matrix;
            resolved[index] = true;
        }
    }
    for (std::uint32_t index = 0; index < renderables_.size(); ++index) {
        auto cursor = index;
        while (cursor != no_entity && !resolved[cursor]) {
            ancestry.push_back(cursor);
            const auto parent = renderables_[cursor].parent;
            cursor = parent ? dense_index(*parent) : no_entity;
        }
        auto world = cursor == no_entity ? glm::mat4{1.0F} : matrices[cursor];
        while (!ancestry.empty()) {
            const auto current = ancestry.back();
            const auto& renderable = renderables_[current];
            const auto& fixed = renderable.fixed_local_from_parent;
            world *=
                fixed
                    ? *fixed
                    : local_matrix(transform_for(renderable, elapsed_seconds));
            matrices[current] = world;
            resolved[current] = true;
            ancestry.pop_back();
        }
    }
    return matrices;
}

std::vector<render::DrawPacket>
SceneWorld::build_draw_packets(const MeshResolver& resolve_mesh,
                               double elapsed_seconds,
                               std::span<const WorldTransform> overrides) const
{
    const auto matrices = world_matrices(elapsed_seconds, overrides);
    std::vector<std::size_t> draw_order(renderables_.size());
    std::iota(draw_order.begin(), draw_order.end(), std::size_t{0});
    std::stable_sort(draw_order.begin(),
                     draw_order.end(),
                     [this](std::size_t left, std::size_t right) {
                         return renderables_[left].sort_key <
                                renderables_[right].sort_key;
                     });

    std::vector<render::DrawPacket> packets{};
    packets.reserve(renderables_.size());
    for (const auto index : draw_order) {
        const auto& renderable = renderables_[index];
        packets.push_back(render::DrawPacket{
            .mesh_handle = renderable.mesh,
            .material_handle = renderable.material,
            .pipeline_handle = renderable.pipeline,
            .mesh = resolve_mesh(renderable.mesh),
            .model = matrices[index],
            .local_bounds_sphere = renderable.local_bounds_sphere,
            .sort_key = renderable.sort_key,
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
