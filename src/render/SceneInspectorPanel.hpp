#pragma once

#include "scene/Components.hpp"

#include <volk.h>

#include <cstddef>
#include <span>

namespace lg {

struct CameraGpuData;

namespace scene {
class SceneWorld;
struct WorldTransform;
} // namespace scene

namespace render {

class SceneInspectorPanel {
  public:
    void draw(bool& open,
              scene::SceneWorld& scene,
              const CameraGpuData& camera,
              VkExtent2D extent,
              double elapsed_seconds,
              std::span<const scene::WorldTransform> poses,
              bool edit_lights);
    void reset_selection() noexcept;

  private:
    enum class ColliderOverlay { off, selected, all };

    scene::EntityId selected_{};
    std::size_t selected_light_{0};
    ColliderOverlay collider_overlay_{ColliderOverlay::off};
};

} // namespace render
} // namespace lg
