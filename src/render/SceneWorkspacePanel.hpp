#pragma once

#include "scene/Components.hpp"

#include <cstddef>
#include <optional>
#include <string_view>

namespace lg::scene {
class SceneWorld;
}

namespace lg::render {

enum class WorkspaceMode { welcome, editing, playing, demos };
enum class WorkspaceAction {
    play_sample,
    open_scene,
    edit_sample,
    save_copy,
    play,
    stop,
    welcome,
    demos,
    show_spacetime,
    open_rendering,
    choose_exit_scene,
};

class SceneWorkspacePanel {
  public:
    [[nodiscard]] std::optional<WorkspaceAction>
    draw(WorkspaceMode mode,
         scene::SceneWorld& world,
         std::string_view scene_label,
         std::string_view version,
         std::string_view error,
         std::string_view status,
         bool unsaved);
    [[nodiscard]] bool consume_modified() noexcept;
    [[nodiscard]] scene::EntityId selection() const noexcept;
    void reset_selection() noexcept;

  private:
    void draw_entities(scene::SceneWorld& world);
    void draw_lights(scene::SceneWorld& world);
    [[nodiscard]] std::optional<WorkspaceAction>
    draw_gameplay(scene::SceneWorld& world);
    [[nodiscard]] std::optional<WorkspaceAction>
    confirm_navigation(std::optional<WorkspaceAction> action, bool unsaved);

    scene::EntityId selected_{};
    std::size_t selected_light_{0};
    std::optional<WorkspaceAction> pending_navigation_{};
    bool modified_{false};
};

} // namespace lg::render
