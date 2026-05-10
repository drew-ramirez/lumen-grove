#pragma once

#include "render/DrawPacket.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include <glm/vec3.hpp>

namespace lg::render {
class Mesh;
}

namespace lg::scene {

enum class MeshId {
    cube,
    obj_model,
};

struct MeshRegistry {
    const render::Mesh& cube;
    const render::Mesh& obj_model;
};

struct Renderable {
    std::string name{};
    MeshId mesh{MeshId::cube};
    glm::vec3 position{};
    glm::vec3 scale{1.0F, 1.0F, 1.0F};
    glm::vec3 rotation_axis{0.0F, 1.0F, 0.0F};
    float rotation_speed{0.0F};
    std::uint32_t sort_key{0};
};

class Scene {
  public:
    void add(Renderable renderable);
    [[nodiscard]] bool remove(std::string_view name);
    [[nodiscard]] std::size_t renderable_count() const noexcept;
    [[nodiscard]] std::vector<render::DrawPacket>
    build_draw_packets(const MeshRegistry& meshes,
                       double elapsed_seconds) const;

  private:
    std::vector<Renderable> renderables_{};
};

[[nodiscard]] Scene create_demo_scene();

} // namespace lg::scene
