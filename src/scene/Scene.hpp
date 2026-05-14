#pragma once

#include "scene/Components.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string_view>
#include <vector>

namespace lg::scene {

class Scene {
  public:
    using MeshResolver = std::function<const render::Mesh*(render::MeshHandle)>;

    std::uint32_t add(Renderable renderable);
    [[nodiscard]] bool remove(std::string_view name);
    [[nodiscard]] std::size_t renderable_count() const noexcept;
    [[nodiscard]] std::span<const Renderable> renderables() const noexcept;
    void set_parent(std::uint32_t child, std::uint32_t parent);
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
    [[nodiscard]] std::vector<render::DrawPacket>
    build_draw_packets(const MeshResolver& resolve_mesh,
                       double elapsed_seconds) const;

  private:
    std::vector<Renderable> renderables_{};
    std::vector<DirectionalLight> directional_lights_{};
    std::vector<PointLight> point_lights_{};
};

[[nodiscard]] Scene create_demo_scene(const SceneMeshHandles& meshes);

} // namespace lg::scene
