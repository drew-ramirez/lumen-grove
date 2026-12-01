#include "render/SceneInspectorPanel.hpp"

#include "core/PathText.hpp"
#include "render/Camera.hpp"
#include "scene/Scene.hpp"

#include <imgui.h>

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <optional>
#include <string>
#include <vector>

namespace lg::render {
namespace {

constexpr float pi = std::numbers::pi_v<float>;
constexpr glm::vec3 x_axis{1.0F, 0.0F, 0.0F};
constexpr glm::vec3 y_axis{0.0F, 1.0F, 0.0F};
constexpr glm::vec3 z_axis{0.0F, 0.0F, 1.0F};

[[nodiscard]] glm::vec3 axis_lengths(const glm::mat4& world)
{
    return {glm::length(glm::vec3{world[0]}),
            glm::length(glm::vec3{world[1]}),
            glm::length(glm::vec3{world[2]})};
}

[[nodiscard]] std::optional<glm::mat3> rotation_basis(const glm::mat4& world,
                                                      glm::vec3 lengths)
{
    if (std::min({lengths.x, lengths.y, lengths.z}) <= 0.0F) {
        return std::nullopt;
    }
    const auto x = glm::vec3{world[0]} / lengths.x;
    const auto vertical =
        glm::vec3{world[1]} - glm::dot(glm::vec3{world[1]}, x) * x;
    const auto y_length = glm::length(vertical);
    if (!std::isfinite(y_length) || y_length <= 0.0F) {
        return std::nullopt;
    }
    const auto y = vertical / y_length;
    return glm::mat3{x, y, glm::cross(x, y)};
}

[[nodiscard]] std::array<float, 7> clip_distances(glm::vec4 p)
{
    return {p.w + p.x,
            p.w - p.x,
            p.w + p.y,
            p.w - p.y,
            p.z,
            p.w - p.z,
            p.w - 0.0001F};
}

struct ColliderWireframe {
    ImDrawList& lines;
    glm::mat4 clip_from_local;
    ImVec2 origin;
    ImVec2 size;
    ImU32 color;
    float thickness;

    void draw_line(glm::vec3 a, glm::vec3 b) const
    {
        const auto from = clip_from_local * glm::vec4{a, 1.0F};
        const auto to = clip_from_local * glm::vec4{b, 1.0F};
        const auto from_planes = clip_distances(from);
        const auto to_planes = clip_distances(to);
        float enter = 0.0F;
        float leave = 1.0F;
        for (std::size_t i = 0; i < from_planes.size(); ++i) {
            const auto start = from_planes[i];
            const auto end = to_planes[i];
            if (!std::isfinite(start) || !std::isfinite(end) ||
                (start < 0.0F && end < 0.0F)) {
                return;
            }
            if (start < 0.0F) {
                enter = std::max(enter, start / (start - end));
            } else if (end < 0.0F) {
                leave = std::min(leave, start / (start - end));
            }
        }
        if (enter >= leave) {
            return;
        }
        const auto screen = [this](glm::vec4 clip) {
            return ImVec2{
                origin.x + (0.5F + 0.5F * clip.x / clip.w) * size.x,
                origin.y + (0.5F - 0.5F * clip.y / clip.w) * size.y,
            };
        };
        lines.AddLine(screen(from + enter * (to - from)),
                      screen(from + leave * (to - from)),
                      color,
                      thickness);
    }
};

void draw_arc(const ColliderWireframe& wire,
              glm::vec3 center,
              float radius,
              glm::vec3 axis_a,
              glm::vec3 axis_b,
              float angle,
              int segments)
{
    auto previous = center + radius * axis_a;
    for (int i = 1; i <= segments; ++i) {
        const auto phase =
            angle * static_cast<float>(i) / static_cast<float>(segments);
        const auto next = center + radius * (std::cos(phase) * axis_a +
                                             std::sin(phase) * axis_b);
        wire.draw_line(previous, next);
        previous = next;
    }
}

void draw_sphere(const ColliderWireframe& wire, float radius)
{
    draw_arc(wire, {}, radius, x_axis, y_axis, 2.0F * pi, 24);
    draw_arc(wire, {}, radius, x_axis, z_axis, 2.0F * pi, 24);
    draw_arc(wire, {}, radius, y_axis, z_axis, 2.0F * pi, 24);
}

void draw_capsule(const ColliderWireframe& wire,
                  float radius,
                  float half_height)
{
    if (half_height == 0.0F) {
        draw_sphere(wire, radius);
        return;
    }
    const glm::vec3 top{0.0F, half_height, 0.0F};
    draw_arc(wire, top, radius, x_axis, z_axis, 2.0F * pi, 24);
    draw_arc(wire, -top, radius, x_axis, z_axis, 2.0F * pi, 24);
    for (const auto axis : {x_axis, z_axis}) {
        draw_arc(wire, top, radius, axis, y_axis, pi, 12);
        draw_arc(wire, -top, radius, axis, -y_axis, pi, 12);
        wire.draw_line(-top + radius * axis, top + radius * axis);
        wire.draw_line(-top - radius * axis, top - radius * axis);
    }
}

void draw_box(const ColliderWireframe& wire, glm::vec3 half_extents)
{
    constexpr std::array<glm::vec3, 8> corners{{
        {-1.0F, -1.0F, -1.0F},
        {1.0F, -1.0F, -1.0F},
        {1.0F, 1.0F, -1.0F},
        {-1.0F, 1.0F, -1.0F},
        {-1.0F, -1.0F, 1.0F},
        {1.0F, -1.0F, 1.0F},
        {1.0F, 1.0F, 1.0F},
        {-1.0F, 1.0F, 1.0F},
    }};
    constexpr std::array<std::array<std::size_t, 2>, 12> edges{{
        {0, 1},
        {1, 2},
        {2, 3},
        {3, 0},
        {4, 5},
        {5, 6},
        {6, 7},
        {7, 4},
        {0, 4},
        {1, 5},
        {2, 6},
        {3, 7},
    }};
    for (const auto& [a, b] : edges) {
        wire.draw_line(half_extents * corners[a], half_extents * corners[b]);
    }
}

void draw_shape(const ColliderWireframe& wire,
                const scene::BoxCollider& shape,
                glm::vec3 scale)
{
    draw_box(wire, shape.half_extents * scale);
}

void draw_shape(const ColliderWireframe& wire,
                const scene::SphereCollider& shape,
                glm::vec3 scale)
{
    draw_sphere(wire, shape.radius * std::max({scale.x, scale.y, scale.z}));
}

void draw_shape(const ColliderWireframe& wire,
                const scene::CapsuleCollider& shape,
                glm::vec3 scale)
{
    draw_capsule(wire,
                 shape.radius * std::max(scale.x, scale.z),
                 shape.half_height * scale.y);
}

void draw_collider(const scene::Renderable& entity,
                   const glm::mat4& world,
                   const CameraGpuData& camera,
                   bool selected)
{
    const auto& player = entity.gameplay.player;
    const auto& body = entity.gameplay.physics;
    if (!player && !body) {
        return;
    }
    const auto scale = axis_lengths(world);
    const auto rotation =
        player ? std::optional{glm::mat3{1.0F}} : rotation_basis(world, scale);
    if (!rotation) {
        return;
    }
    auto transform = glm::mat4{*rotation};
    transform[3] = world[3];
    const auto* viewport = ImGui::GetMainViewport();
    const auto color = body && body->sensor ? IM_COL32(255, 188, 54, 220)
                                            : IM_COL32(96, 210, 255, 220);
    const ColliderWireframe wire{
        .lines = *ImGui::GetBackgroundDrawList(),
        .clip_from_local = camera.view_projection * transform,
        .origin = viewport->Pos,
        .size = viewport->Size,
        .color = color,
        .thickness = selected ? 2.5F : 1.25F,
    };
    if (player) {
        draw_shape(wire, player->collider, scale);
    } else {
        std::visit([&](const auto& shape) { draw_shape(wire, shape, scale); },
                   body->collider);
    }
}

[[nodiscard]] std::string entity_label(const scene::Renderable& entity)
{
    const auto& name = entity.name;
    const auto& id = entity.persistent_id;
    if (!id.empty()) {
        if (name.empty() || name == id) {
            return id;
        }
        return name + " (" + id + ")";
    }
    return (name.empty() ? "Unnamed entity" : name) + " [" +
           std::to_string(entity.id.index()) + "]";
}

void value_xyz(const char* label, glm::vec3 value)
{
    ImGui::Text("%s  %.3f, %.3f, %.3f", label, value.x, value.y, value.z);
}

void collider_properties(const scene::BoxCollider& shape)
{
    ImGui::TextUnformatted("Box");
    value_xyz("Half extents", shape.half_extents);
}

void collider_properties(const scene::SphereCollider& shape)
{
    ImGui::TextUnformatted("Sphere");
    ImGui::Text("Radius  %.3f", shape.radius);
}

void collider_properties(const scene::CapsuleCollider& shape)
{
    ImGui::TextUnformatted("Capsule");
    ImGui::Text("Radius  %.3f", shape.radius);
    ImGui::Text("Cylinder height  %.3f", 2.0F * shape.half_height);
}

[[nodiscard]] const char* body_type_name(scene::PhysicsBodyType type)
{
    switch (type) {
    case scene::PhysicsBodyType::static_body:
        return "Static";
    case scene::PhysicsBodyType::kinematic:
        return "Kinematic";
    case scene::PhysicsBodyType::dynamic:
        return "Dynamic";
    }
    return "Unknown";
}

void draw_entity_properties(const scene::Renderable& entity,
                            const glm::mat4& world)
{
    ImGui::SeparatorText("World transform");
    const auto scale = axis_lengths(world);
    value_xyz("Position", glm::vec3{world[3]});
    if (const auto basis = rotation_basis(world, scale)) {
        value_xyz("Rotation (degrees)",
                  glm::degrees(glm::eulerAngles(glm::quat_cast(*basis))));
    }
    value_xyz("Scale", scale);

    const auto& gameplay = entity.gameplay;
    if (gameplay.player) {
        ImGui::SeparatorText("Player collider");
        collider_properties(gameplay.player->collider);
        ImGui::Text("Move speed  %.2f m/s", gameplay.player->move_speed);
    } else if (gameplay.physics) {
        const auto& physics = *gameplay.physics;
        ImGui::SeparatorText(physics.sensor ? "Trigger" : "Collider");
        ImGui::TextUnformatted(body_type_name(physics.body_type));
        std::visit([](const auto& shape) { collider_properties(shape); },
                   physics.collider);
    }

    if (gameplay.audio) {
        const auto& audio = *gameplay.audio;
        ImGui::SeparatorText("Audio emitter");
        ImGui::TextWrapped("%s", path_utf8(audio.clip).c_str());
        ImGui::Text("Gain  %.2f    Pitch  %.2f", audio.gain, audio.pitch);
        ImGui::Text("Loop  %s", audio.looping ? "On" : "Off");
        ImGui::Text("Play on start  %s", audio.play_on_start ? "On" : "Off");
        ImGui::Text("Spatial audio  %s", audio.spatial ? "On" : "Off");
    }
}

void choose_entity(std::span<const scene::Renderable> entities,
                   scene::EntityId& selected,
                   const scene::Renderable& current)
{
    if (!ImGui::BeginCombo("Entity", entity_label(current).c_str())) {
        return;
    }
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(entities.size()));
    while (clipper.Step()) {
        for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
            const auto& entity = entities[static_cast<std::size_t>(row)];
            const bool active = entity.id == selected;
            ImGui::PushID(static_cast<int>(entity.id.index()));
            ImGui::PushID(static_cast<int>(entity.id.generation()));
            if (ImGui::Selectable(entity_label(entity).c_str(), active)) {
                selected = entity.id;
            }
            if (active) {
                ImGui::SetItemDefaultFocus();
            }
            ImGui::PopID();
            ImGui::PopID();
        }
    }
    ImGui::EndCombo();
}

void draw_lights(scene::SceneWorld& scene,
                 std::size_t& selection,
                 bool editable)
{
    const auto directional = scene.directional_lights();
    const auto point = scene.point_lights();
    const auto count = directional.size() + point.size();
    if (count == 0) {
        ImGui::TextUnformatted("No lights in this scene");
        return;
    }
    selection = std::min(selection, count - 1);
    const auto label = [directional](std::size_t index) {
        if (index < directional.size()) {
            return "Directional " + std::to_string(index + 1);
        }
        return "Point " + std::to_string(index - directional.size() + 1);
    };
    if (ImGui::BeginCombo("Light", label(selection).c_str())) {
        for (std::size_t i = 0; i < count; ++i) {
            if (ImGui::Selectable(label(i).c_str(), i == selection)) {
                selection = i;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::PushID(static_cast<int>(selection));
    ImGui::BeginDisabled(!editable);
    if (selection < directional.size()) {
        auto& light = directional[selection];
        ImGui::SliderFloat3("Direction", &light.direction.x, -1.0F, 1.0F);
        ImGui::ColorEdit3("Color", &light.color.x);
        ImGui::DragFloat("Intensity",
                         &light.intensity,
                         0.05F,
                         0.0F,
                         std::numeric_limits<float>::max(),
                         "%.2f",
                         ImGuiSliderFlags_AlwaysClamp);
    } else {
        auto& light = point[selection - directional.size()];
        ImGui::DragFloat3("Position", &light.position.x, 0.05F);
        ImGui::ColorEdit3("Color", &light.color.x);
        ImGui::DragFloat("Intensity",
                         &light.intensity,
                         0.05F,
                         0.0F,
                         std::numeric_limits<float>::max(),
                         "%.2f",
                         ImGuiSliderFlags_AlwaysClamp);
        ImGui::DragFloat("Radius",
                         &light.radius,
                         0.05F,
                         0.01F,
                         std::numeric_limits<float>::max(),
                         "%.2f",
                         ImGuiSliderFlags_AlwaysClamp);
    }
    ImGui::EndDisabled();
    ImGui::PopID();
}

} // namespace

void SceneInspectorPanel::draw(bool& open,
                               scene::SceneWorld& scene,
                               const CameraGpuData& camera,
                               VkExtent2D extent,
                               double elapsed_seconds,
                               std::span<const scene::WorldTransform> poses,
                               bool edit_lights)
{
    if (!open) {
        return;
    }
    const auto entities = scene.renderables();
    const auto* selected = scene.renderable(selected_);
    if (!selected && !entities.empty()) {
        const auto player =
            std::ranges::find_if(entities, [](const auto& entity) {
                return entity.gameplay.player.has_value();
            });
        selected = player != entities.end() ? &*player : &entities.front();
        selected_ = selected->id;
    }

    std::vector<glm::mat4> matrices;
    const auto* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos({viewport->WorkPos.x + viewport->WorkSize.x - 16.0F,
                             viewport->WorkPos.y + 72.0F},
                            ImGuiCond_FirstUseEver,
                            {1.0F, 0.0F});
    ImGui::SetNextWindowSize({340.0F, 430.0F}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Scene Inspector", &open) && open) {
        int overlay = static_cast<int>(collider_overlay_);
        if (ImGui::Combo("Collider overlay",
                         &overlay,
                         "Off\0Selected entity\0All colliders\0")) {
            collider_overlay_ = static_cast<ColliderOverlay>(overlay);
        }
        if (ImGui::BeginTabBar("Scene objects")) {
            if (ImGui::BeginTabItem("Entities")) {
                if (selected) {
                    choose_entity(entities, selected_, *selected);
                    selected = scene.renderable(selected_);
                    matrices = scene.world_matrices(elapsed_seconds, poses);
                    const auto index =
                        static_cast<std::size_t>(selected - entities.data());
                    draw_entity_properties(*selected, matrices[index]);
                } else {
                    ImGui::TextUnformatted("No entities in this scene");
                }
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Lights")) {
                draw_lights(scene, selected_light_, edit_lights);
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
    }
    ImGui::End();

    if (!open || collider_overlay_ == ColliderOverlay::off ||
        entities.empty() || extent.width == 0 || extent.height == 0) {
        return;
    }
    if (matrices.empty()) {
        matrices = scene.world_matrices(elapsed_seconds, poses);
    }
    for (std::size_t index = 0; index < entities.size(); ++index) {
        const auto& entity = entities[index];
        const bool active = entity.id == selected_;
        if (active || collider_overlay_ == ColliderOverlay::all) {
            draw_collider(entity, matrices[index], camera, active);
        }
    }
}

void SceneInspectorPanel::reset_selection() noexcept
{
    selected_ = {};
    selected_light_ = 0;
}

} // namespace lg::render
