#pragma once

#include "scene/Components.hpp"
#include "scene/SceneAssetCatalog.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string_view>
#include <vector>

namespace lg::scene {

struct WorldTransform {
    EntityId entity{};
    glm::mat4 matrix{1.0F};
};

class SceneWorld {
  public:
    using MeshResolver = std::function<const render::Mesh*(render::MeshHandle)>;

    EntityId add(Renderable renderable);
    [[nodiscard]] bool remove(EntityId id) noexcept;
    [[nodiscard]] bool remove(std::string_view name);
    [[nodiscard]] Renderable* renderable(EntityId id) noexcept;
    [[nodiscard]] const Renderable* renderable(EntityId id) const noexcept;
    [[nodiscard]] std::size_t renderable_count() const noexcept;
    [[nodiscard]] std::span<const Renderable> renderables() const noexcept;
    [[nodiscard]] SceneAssetCatalog& assets() noexcept
    {
        return assets_;
    }
    [[nodiscard]] const SceneAssetCatalog& assets() const noexcept
    {
        return assets_;
    }
    [[nodiscard]] SceneMetadata& metadata() noexcept
    {
        return metadata_;
    }
    [[nodiscard]] const SceneMetadata& metadata() const noexcept
    {
        return metadata_;
    }
    void bind_render_assets(EntityId id,
                            render::MeshHandle mesh,
                            render::MaterialHandle material,
                            glm::vec4 local_bounds_sphere);
    void set_parent(EntityId child, std::optional<EntityId> parent);
    void add_directional_light(DirectionalLight light);
    void add_point_light(PointLight light);
    [[nodiscard]] std::size_t directional_light_count() const noexcept;
    [[nodiscard]] std::size_t point_light_count() const noexcept;
    [[nodiscard]] std::span<DirectionalLight> directional_lights() noexcept;
    [[nodiscard]] std::span<const DirectionalLight>
    directional_lights() const noexcept;
    [[nodiscard]] std::span<PointLight> point_lights() noexcept;
    [[nodiscard]] std::span<const PointLight> point_lights() const noexcept;
    [[nodiscard]] render::LightingGpuData lighting_gpu_data() const;
    [[nodiscard]] std::vector<glm::mat4>
    world_matrices(double elapsed_seconds,
                   std::span<const WorldTransform> overrides = {}) const;
    [[nodiscard]] std::vector<render::DrawPacket>
    build_draw_packets(const MeshResolver& resolve_mesh,
                       double elapsed_seconds,
                       std::span<const WorldTransform> overrides = {}) const;

  private:
    struct EntitySlot {
        std::uint32_t dense_index{render::invalid_handle_index};
        std::uint32_t generation{1};
        std::uint32_t next_free{render::invalid_handle_index};
    };

    [[nodiscard]] std::uint32_t dense_index(EntityId id) const noexcept;
    void retire_slot(EntityId id) noexcept;

    std::vector<Renderable> renderables_{};
    std::vector<EntitySlot> entities_{};
    std::uint32_t first_free_{render::invalid_handle_index};
    SceneAssetCatalog assets_{};
    SceneMetadata metadata_{};
    std::vector<DirectionalLight> directional_lights_{};
    std::vector<PointLight> point_lights_{};
};

using Scene = SceneWorld;

[[nodiscard]] Scene create_demo_scene(const SceneMeshHandles& meshes);

} // namespace lg::scene
