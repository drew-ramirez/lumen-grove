#include "render/SceneWorkspacePanel.hpp"

#include "core/PathText.hpp"
#include "scene/Scene.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <span>
#include <string>
#include <utility>

#include <glm/geometric.hpp>

namespace lg::render {
namespace {

constexpr float edge = 16.0F;
constexpr ImVec4 accent_button{0.09F, 0.34F, 0.31F, 1.0F};
constexpr ImVec4 accent_hover{0.12F, 0.43F, 0.39F, 1.0F};
constexpr ImVec4 accent_active{0.07F, 0.29F, 0.26F, 1.0F};
constexpr ImVec4 error_color{1.0F, 0.7F, 0.60F, 1.0F};

bool primary_button(const char* label, ImVec2 size = {})
{
    ImGui::PushStyleColor(ImGuiCol_Button, accent_button);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, accent_hover);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, accent_active);
    const bool clicked = ImGui::Button(label, size);
    ImGui::PopStyleColor(3);
    return clicked;
}

void wrapped_text(std::string_view message)
{
    ImGui::PushTextWrapPos(0.0F);
    ImGui::TextUnformatted(message.data(), message.data() + message.size());
    ImGui::PopTextWrapPos();
}

void draw_feedback(std::string_view error, std::string_view status)
{
    if (!error.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, error_color);
        wrapped_text(error);
        ImGui::PopStyleColor();
    } else if (!status.empty()) {
        wrapped_text(status);
    }
}

std::optional<WorkspaceAction> draw_welcome(std::string_view version,
                                            std::string_view error)
{
    const auto& viewport = *ImGui::GetMainViewport();
    const auto center = viewport.GetWorkCenter();
    const float width =
        std::clamp(viewport.WorkSize.x - 2.0F * edge, 1.0F, 430.0F);
    const float max_height = std::max(1.0F, viewport.WorkSize.y - edge);
    ImGui::SetNextWindowPos(center, ImGuiCond_Always, {0.5F, 0.5F});
    ImGui::SetNextWindowSizeConstraints({width, 0.0F}, {width, max_height});
    ImGui::SetNextWindowBgAlpha(0.98F);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {24.0F, 22.0F});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 12.0F);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0F);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {8.0F, 9.0F});
    constexpr auto flags = ImGuiWindowFlags_NoTitleBar |
                           ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                           ImGuiWindowFlags_NoSavedSettings |
                           ImGuiWindowFlags_AlwaysAutoResize;
    std::optional<WorkspaceAction> action;
    if (ImGui::Begin("Lumen Grove", nullptr, flags)) {
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 2.0F);
        ImGui::TextUnformatted("Lumen Grove");
        ImGui::PopFont();
        ImGui::Separator();
        constexpr ImVec2 button_size{-1.0F, 34.0F};
        if (primary_button("Play Sample", button_size)) {
            action = WorkspaceAction::play_sample;
        }
        ImGui::SetItemDefaultFocus();
        if (ImGui::Button("Open Scene", button_size)) {
            action = WorkspaceAction::open_scene;
        }
        if (ImGui::Button("Edit Sample", button_size)) {
            action = WorkspaceAction::edit_sample;
        }
        if (ImGui::Button("Demos", button_size)) {
            action = WorkspaceAction::demos;
        }
        draw_feedback(error, {});
        if (!version.empty()) {
            ImGui::PushStyleColor(
                ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            wrapped_text(version);
            ImGui::PopStyleColor();
        }
    }
    ImGui::End();
    ImGui::PopStyleVar(4);
    return action;
}

std::optional<WorkspaceAction> draw_play_controls(std::string_view error)
{
    const auto& viewport = *ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(
        {viewport.GetWorkCenter().x, viewport.WorkPos.y + edge},
        ImGuiCond_Always,
        {0.5F, 0.0F});
    ImGui::SetNextWindowSizeConstraints(
        {0.0F, 0.0F}, {std::max(96.0F, viewport.WorkSize.x - edge), 260.0F});
    constexpr auto flags =
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoFocusOnAppearing;
    std::optional<WorkspaceAction> action;
    if (ImGui::Begin("Play Controls", nullptr, flags)) {
        if (ImGui::Button("Stop")) {
            action = WorkspaceAction::stop;
        }
        draw_feedback(error, {});
    }
    ImGui::End();
    return action;
}

std::optional<WorkspaceAction> draw_demos(std::string_view error)
{
    const auto& viewport = *ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(
        {viewport.WorkPos.x + edge, viewport.WorkPos.y + edge},
        ImGuiCond_Always);
    constexpr auto flags =
        ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings;
    std::optional<WorkspaceAction> action;
    if (ImGui::Begin("Demos", nullptr, flags)) {
        if (primary_button("Spacetime")) {
            action = WorkspaceAction::show_spacetime;
        }
        ImGui::SameLine();
        if (ImGui::Button("Rendering Controls")) {
            action = WorkspaceAction::open_rendering;
        }
        ImGui::SameLine();
        if (ImGui::Button("Home")) {
            action = WorkspaceAction::welcome;
        }
        draw_feedback(error, {});
    }
    ImGui::End();
    return action;
}

bool finite_vector(const glm::vec3& value) noexcept
{
    return std::isfinite(value.x) && std::isfinite(value.y) &&
           std::isfinite(value.z);
}

bool edit_vector(const char* label, glm::vec3& vector)
{
    auto value = vector;
    if (!ImGui::DragFloat3(label, &value.x, 0.05F) || !finite_vector(value)) {
        return false;
    }
    vector = value;
    return true;
}

bool edit_positive(const char* label, float& value, float minimum = 0.0F)
{
    float input = value;
    if (!ImGui::DragFloat(label,
                          &input,
                          0.05F,
                          minimum,
                          std::numeric_limits<float>::max(),
                          "%.2f",
                          ImGuiSliderFlags_AlwaysClamp) ||
        !std::isfinite(input)) {
        return false;
    }
    value = input;
    return true;
}

bool edit_light_color(glm::vec3& color, float& intensity)
{
    auto input = color;
    bool changed = edit_positive("Intensity", intensity);
    if (ImGui::ColorEdit3("Color", &input.x) && finite_vector(input)) {
        color = input;
        changed = true;
    }
    return changed;
}

bool has_gameplay_controls(const scene::Renderable& entity)
{
    const auto& gameplay = entity.gameplay;
    return gameplay.switch_control || gameplay.door || gameplay.scene_exit;
}

bool is_door_target(const scene::Renderable& entity)
{
    const auto& gameplay = entity.gameplay;
    return gameplay.door && !entity.persistent_id.empty() && gameplay.physics &&
           gameplay.physics->body_type == scene::PhysicsBodyType::kinematic &&
           !gameplay.physics->sensor;
}

std::string door_label(const scene::Renderable& door,
                       std::span<const scene::Renderable> entities)
{
    if (door.name.empty()) {
        return door.persistent_id;
    }
    const bool shares_name =
        std::ranges::any_of(entities, [&door](const auto& entity) {
            return entity.id != door.id && entity.name == door.name &&
                   is_door_target(entity);
        });
    return shares_name ? door.name + " (" + door.persistent_id + ")"
                       : door.name;
}

bool edit_gameplay_positive(const char* label, float& value)
{
    auto input = value;
    if (ImGui::InputFloat(label, &input, 0.0F, 0.0F, "%.6g") &&
        std::isfinite(input) && input > 0.0F && input != value) {
        value = input;
        return true;
    }
    return false;
}

bool edit_switch(scene::SwitchComponent& control,
                 std::span<const scene::Renderable> entities)
{
    const auto chosen = std::ranges::find_if(entities, [&](const auto& entity) {
        return entity.persistent_id == control.door && is_door_target(entity);
    });
    const auto label = chosen != entities.end() ? door_label(*chosen, entities)
                                                : "Choose a door";
    bool changed = false;
    if (ImGui::BeginCombo("Opens Door", label.c_str())) {
        for (const auto& entity : entities) {
            if (!is_door_target(entity)) {
                continue;
            }
            ImGui::PushID(static_cast<int>(entity.id.index()));
            const bool selected = entity.persistent_id == control.door;
            if (ImGui::Selectable(door_label(entity, entities).c_str(),
                                  selected) &&
                !selected) {
                control.door = entity.persistent_id;
                changed = true;
            }
            if (selected) {
                ImGui::SetItemDefaultFocus();
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    return edit_gameplay_positive("Reach", control.reach) || changed;
}

bool edit_door(scene::DoorComponent& door)
{
    auto offset = door.open_offset;
    const bool moved = edit_vector("Opening Offset", offset) &&
                       offset != glm::vec3{} && offset != door.open_offset;
    if (moved) {
        door.open_offset = offset;
    }
    return edit_gameplay_positive("Opening Time (s)", door.open_seconds) ||
           moved;
}

} // namespace

std::optional<WorkspaceAction>
SceneWorkspacePanel::draw(WorkspaceMode mode,
                          scene::SceneWorld& world,
                          std::string_view scene_label,
                          std::string_view version,
                          std::string_view error,
                          std::string_view status,
                          bool unsaved)
{
    switch (mode) {
    case WorkspaceMode::welcome:
        return draw_welcome(version, error);
    case WorkspaceMode::playing:
        return draw_play_controls(error);
    case WorkspaceMode::demos:
        return draw_demos(error);
    case WorkspaceMode::editing:
        break;
    }

    const auto& viewport = *ImGui::GetMainViewport();
    const float max_width = std::max(1.0F, viewport.WorkSize.x - 2.0F * edge);
    const float max_height = std::max(1.0F, viewport.WorkSize.y - 2.0F * edge);
    ImGui::SetNextWindowPos(
        {viewport.WorkPos.x + edge, viewport.WorkPos.y + edge},
        ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(
        {std::min(328.0F, max_width), std::min(460.0F, max_height)},
        ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints(
        {std::min(290.0F, max_width), std::min(220.0F, max_height)},
        {max_width, max_height});
    ImGui::SetNextWindowBgAlpha(0.94F);
    constexpr auto flags =
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings;
    std::optional<WorkspaceAction> action;
    if (ImGui::Begin("Edit Scene", nullptr, flags)) {
        if (!scene_label.empty()) {
            wrapped_text(scene_label);
        }
        if (primary_button("Play")) {
            action = WorkspaceAction::play;
        }
        ImGui::SameLine();
        if (ImGui::Button("Save Copy")) {
            action = WorkspaceAction::save_copy;
        }
        ImGui::SameLine();
        if (ImGui::Button("Open Scene")) {
            action = WorkspaceAction::open_scene;
        }
        ImGui::SameLine();
        if (ImGui::Button("Home")) {
            action = WorkspaceAction::welcome;
        }
        draw_feedback(error, status);
        if (unsaved) {
            ImGui::TextDisabled("Unsaved changes");
        }
        ImGui::Spacing();
        if (ImGui::BeginTabBar("Scene contents")) {
            if (ImGui::BeginTabItem("Entities")) {
                draw_entities(world);
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Lights")) {
                draw_lights(world);
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Gameplay")) {
                if (const auto gameplay_action = draw_gameplay(world)) {
                    action = gameplay_action;
                }
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        ImGui::Spacing();
        ImGui::TextDisabled("Right-drag to look. WASD and Q/E to move.");
        action = confirm_navigation(action, unsaved || modified_);
    }
    ImGui::End();
    return action;
}

void SceneWorkspacePanel::draw_entities(scene::SceneWorld& world)
{
    const auto entities = world.renderables();
    if (entities.empty()) {
        ImGui::TextUnformatted("No entities in this scene");
        return;
    }
    if (world.renderable(selected_) == nullptr) {
        selected_ = entities.front().id;
    }

    const float list_height =
        ImGui::GetTextLineHeightWithSpacing() *
            static_cast<float>(std::min<std::size_t>(entities.size(), 9)) +
        2.0F * ImGui::GetStyle().FramePadding.y;
    if (ImGui::BeginListBox("##Entities", {-1.0F, list_height})) {
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(entities.size()));
        while (clipper.Step()) {
            for (int index = clipper.DisplayStart; index < clipper.DisplayEnd;
                 ++index) {
                const auto& entity = entities[static_cast<std::size_t>(index)];
                ImGui::PushID(static_cast<int>(entity.id.index()));
                if (ImGui::Selectable(entity.name.empty() ? "Entity"
                                                          : entity.name.c_str(),
                                      entity.id == selected_)) {
                    selected_ = entity.id;
                }
                ImGui::PopID();
            }
        }
        ImGui::EndListBox();
    }

    auto* entity = world.renderable(selected_);
    if (entity == nullptr) {
        return;
    }
    ImGui::PushID(static_cast<int>(entity->id.index()));
    const char* label = entity->parent ? "Local Position" : "Position";
    if (auto& local_matrix = entity->fixed_local_from_parent) {
        auto& translation = (*local_matrix)[3];
        glm::vec3 position{translation};
        if (edit_vector(label, position)) {
            translation = glm::vec4{position, translation.w};
            modified_ = true;
        }
    } else if (edit_vector(label, entity->position)) {
        modified_ = true;
    }
    ImGui::PopID();
}

void SceneWorkspacePanel::draw_lights(scene::SceneWorld& world)
{
    const auto directionals = world.directional_lights();
    const auto points = world.point_lights();
    const auto count = directionals.size() + points.size();
    if (count == 0) {
        ImGui::TextUnformatted("No lights in this scene");
        return;
    }
    selected_light_ = std::min(selected_light_, count - 1);
    const auto light_name = [directionals](std::size_t index) {
        if (index < directionals.size()) {
            return "Directional " + std::to_string(index + 1);
        }
        return "Point " + std::to_string(index - directionals.size() + 1);
    };
    if (ImGui::BeginCombo("Light", light_name(selected_light_).c_str())) {
        for (std::size_t index = 0; index < count; ++index) {
            if (ImGui::Selectable(light_name(index).c_str(),
                                  index == selected_light_)) {
                selected_light_ = index;
            }
        }
        ImGui::EndCombo();
    }

    ImGui::PushID(static_cast<int>(selected_light_));
    if (selected_light_ < directionals.size()) {
        auto& light = directionals[selected_light_];
        auto direction = light.direction;
        if (edit_vector("Direction", direction) &&
            glm::dot(direction, direction) > 1.0e-8F) {
            light.direction = direction;
            modified_ = true;
        }
        modified_ = edit_light_color(light.color, light.intensity) || modified_;
    } else {
        auto& light = points[selected_light_ - directionals.size()];
        modified_ = edit_vector("Position", light.position) || modified_;
        modified_ = edit_positive("Radius", light.radius, 0.01F) || modified_;
        modified_ = edit_light_color(light.color, light.intensity) || modified_;
    }
    ImGui::PopID();
}

std::optional<WorkspaceAction>
SceneWorkspacePanel::draw_gameplay(scene::SceneWorld& world)
{
    const auto entities = world.renderables();
    const auto count = std::ranges::count_if(entities, has_gameplay_controls);
    if (count == 0) {
        ImGui::TextUnformatted("No switches, doors, or exits in this scene.");
        return std::nullopt;
    }
    if (const auto* entity = world.renderable(selected_);
        entity == nullptr || !has_gameplay_controls(*entity)) {
        selected_ = std::ranges::find_if(entities, has_gameplay_controls)->id;
    }

    const float list_height =
        ImGui::GetTextLineHeightWithSpacing() *
            static_cast<float>(std::min(count, decltype(count){5})) +
        2.0F * ImGui::GetStyle().FramePadding.y;
    if (ImGui::BeginListBox("##GameplayEntities", {-1.0F, list_height})) {
        for (const auto& entity : entities) {
            if (!has_gameplay_controls(entity)) {
                continue;
            }
            ImGui::PushID(static_cast<int>(entity.id.index()));
            if (ImGui::Selectable(entity.name.empty() ? "Entity"
                                                      : entity.name.c_str(),
                                  entity.id == selected_)) {
                selected_ = entity.id;
            }
            ImGui::PopID();
        }
        ImGui::EndListBox();
    }

    auto& gameplay = world.renderable(selected_)->gameplay;
    ImGui::PushID(static_cast<int>(selected_.index()));
    if (auto& control = gameplay.switch_control) {
        modified_ = edit_switch(*control, entities) || modified_;
    }
    if (auto& door = gameplay.door) {
        modified_ = edit_door(*door) || modified_;
    }
    std::optional<WorkspaceAction> action;
    if (const auto& exit = gameplay.scene_exit) {
        ImGui::TextUnformatted("Destination Scene");
        wrapped_text(exit->scene.empty() ? "No destination selected"
                                         : path_utf8(exit->scene));
        if (ImGui::Button("Choose Scene...")) {
            action = WorkspaceAction::choose_exit_scene;
        }
    }
    ImGui::PopID();
    return action;
}

std::optional<WorkspaceAction>
SceneWorkspacePanel::confirm_navigation(std::optional<WorkspaceAction> action,
                                        bool unsaved)
{
    constexpr auto modal = "Discard unsaved changes?";
    if (unsaved && (action == WorkspaceAction::open_scene ||
                    action == WorkspaceAction::welcome)) {
        pending_navigation_ = std::exchange(action, std::nullopt);
        ImGui::OpenPopup(modal);
    }
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetWorkCenter(),
                            ImGuiCond_Appearing,
                            {0.5F, 0.5F});
    if (ImGui::BeginPopupModal(modal,
                               nullptr,
                               ImGuiWindowFlags_AlwaysAutoResize |
                                   ImGuiWindowFlags_NoSavedSettings)) {
        if (ImGui::Button("Keep Editing")) {
            pending_navigation_.reset();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SetItemDefaultFocus();
        ImGui::SameLine();
        if (ImGui::Button("Discard Changes")) {
            action = std::exchange(pending_navigation_, std::nullopt);
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    return action;
}

bool SceneWorkspacePanel::consume_modified() noexcept
{
    return std::exchange(modified_, false);
}

scene::EntityId SceneWorkspacePanel::selection() const noexcept
{
    return selected_;
}

void SceneWorkspacePanel::reset_selection() noexcept
{
    selected_ = {};
    selected_light_ = 0;
    pending_navigation_.reset();
    modified_ = false;
}

} // namespace lg::render
