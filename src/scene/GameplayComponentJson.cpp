#include "scene/GameplayComponentJson.hpp"

#include "core/PathText.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>

#include <nlohmann/json.hpp>

namespace lg::scene {
namespace {

using Json = nlohmann::json;
using namespace std::string_view_literals;

constexpr float max_float = std::numeric_limits<float>::max();
constexpr std::array body_types{
    std::pair{"static"sv, PhysicsBodyType::static_body},
    std::pair{"kinematic"sv, PhysicsBodyType::kinematic},
    std::pair{"dynamic"sv, PhysicsBodyType::dynamic},
};

[[noreturn]] void invalid_field(std::string_view field, std::string_view error)
{
    throw std::runtime_error("Scene gameplay field '" + std::string{field} +
                             "' " + std::string{error} + ".");
}

[[nodiscard]] const Json* object_field(const Json& object, const char* key)
{
    const auto field = object.find(key);
    if (field == object.end()) {
        return nullptr;
    }
    if (!field->is_object()) {
        invalid_field(key, "must be an object");
    }
    return &*field;
}

[[nodiscard]] float number(const Json& field, std::string_view key)
{
    if (!field.is_number()) {
        invalid_field(key, "must be a number");
    }
    const auto value = field.get<double>();
    if (!(-max_float <= value && value <= max_float)) {
        invalid_field(key, "contains an out-of-range number");
    }
    const auto result = static_cast<float>(value);
    if (result == 0.0F && value != 0.0) {
        invalid_field(key, "contains an out-of-range number");
    }
    return result;
}

[[nodiscard]] float
number_field(const Json& object, const char* key, float fallback)
{
    const auto field = object.find(key);
    return field == object.end() ? fallback : number(*field, key);
}

void require_range(float value,
                   float minimum,
                   float maximum,
                   std::string_view key)
{
    if (!(minimum <= value && value <= maximum)) {
        invalid_field(key, "contains an out-of-range number");
    }
}

void require_positive(float value, std::string_view key)
{
    if (!(0.0F < value && value <= max_float)) {
        invalid_field(key, "must be finite and positive");
    }
}

[[nodiscard]] glm::vec3 vector3(const Json& field, std::string_view key)
{
    if (!field.is_array() || field.size() != 3) {
        invalid_field(key, "must hold three numbers");
    }
    return {number(field.at(0), key),
            number(field.at(1), key),
            number(field.at(2), key)};
}

[[nodiscard]] PhysicsCollider decode_collider(const Json& object)
{
    const auto shape = object.value("shape", std::string{"box"});
    if (shape == "box") {
        BoxCollider box{};
        if (const auto field = object.find("halfExtents");
            field != object.end()) {
            box.half_extents = vector3(*field, "halfExtents");
        }
        return box;
    }
    if (shape == "sphere") {
        return SphereCollider{
            number_field(object, "radius", SphereCollider{}.radius)};
    }
    if (shape == "capsule") {
        const CapsuleCollider defaults{};
        return CapsuleCollider{
            number_field(object, "radius", defaults.radius),
            number_field(object, "halfHeight", defaults.half_height)};
    }
    invalid_field("shape", "must be box, sphere, or capsule");
}

[[nodiscard]] Json encode_collider(const PhysicsCollider& collider)
{
    return std::visit(
        [](const auto& shape) -> Json {
            using Shape = std::decay_t<decltype(shape)>;
            if constexpr (std::is_same_v<Shape, BoxCollider>) {
                const auto& half = shape.half_extents;
                return {{"shape", "box"},
                        {"halfExtents", {half.x, half.y, half.z}}};
            } else if constexpr (std::is_same_v<Shape, SphereCollider>) {
                return {{"shape", "sphere"}, {"radius", shape.radius}};
            } else {
                return {{"shape", "capsule"},
                        {"radius", shape.radius},
                        {"halfHeight", shape.half_height}};
            }
        },
        collider);
}

void validate_physics(const PhysicsComponent& component)
{
    if (component.body_type == PhysicsBodyType::dynamic) {
        require_positive(component.mass, "mass");
    } else {
        require_range(component.mass, 0.0F, max_float, "mass");
    }
    require_range(component.friction, 0.0F, max_float, "friction");
    require_range(component.restitution, 0.0F, 1.0F, "restitution");
    std::visit(
        [](const auto& shape) {
            using Shape = std::decay_t<decltype(shape)>;
            if constexpr (std::is_same_v<Shape, BoxCollider>) {
                require_positive(shape.half_extents.x, "halfExtents");
                require_positive(shape.half_extents.y, "halfExtents");
                require_positive(shape.half_extents.z, "halfExtents");
            } else {
                require_positive(shape.radius, "radius");
                if constexpr (std::is_same_v<Shape, CapsuleCollider>) {
                    require_positive(shape.half_height, "halfHeight");
                }
            }
        },
        component.collider);
}

[[nodiscard]] PhysicsComponent decode_physics(const Json& object)
{
    const auto type = object.value("bodyType", std::string{"static"});
    const auto entry = std::ranges::find_if(
        body_types, [&](const auto& item) { return item.first == type; });
    if (entry == body_types.end()) {
        invalid_field("bodyType", "must be static, kinematic, or dynamic");
    }
    PhysicsComponent physics{.body_type = entry->second};
    if (const auto* collider = object_field(object, "collider")) {
        physics.collider = decode_collider(*collider);
    }
    physics.mass = number_field(object, "mass", physics.mass);
    physics.friction = number_field(object, "friction", physics.friction);
    physics.restitution =
        number_field(object, "restitution", physics.restitution);
    physics.sensor = object.value("sensor", physics.sensor);
    validate_physics(physics);
    return physics;
}

[[nodiscard]] Json encode_physics(const PhysicsComponent& component)
{
    const auto entry = std::ranges::find_if(body_types, [&](const auto& item) {
        return item.second == component.body_type;
    });
    if (entry == body_types.end()) {
        invalid_field("bodyType", "has an unknown value");
    }
    validate_physics(component);
    return {{"bodyType", entry->first},
            {"collider", encode_collider(component.collider)},
            {"mass", component.mass},
            {"friction", component.friction},
            {"restitution", component.restitution},
            {"sensor", component.sensor}};
}

void validate_audio(const AudioComponent& component, std::string_view clip)
{
    if (clip.empty() || clip.find('\0') != std::string_view::npos) {
        invalid_field("clip", "must be a nonempty file path");
    }
    require_range(component.gain, 0.0F, max_float, "gain");
    require_positive(component.pitch, "pitch");
}

[[nodiscard]] AudioComponent decode_audio(const Json& object)
{
    const auto clip = object.value("clip", std::string{});
    AudioComponent audio{};
    audio.gain = number_field(object, "gain", audio.gain);
    audio.pitch = number_field(object, "pitch", audio.pitch);
    audio.looping = object.value("looping", audio.looping);
    audio.play_on_start = object.value("playOnStart", audio.play_on_start);
    audio.spatial = object.value("spatial", audio.spatial);
    validate_audio(audio, clip);
    audio.clip = path_from_utf8(clip);
    return audio;
}

[[nodiscard]] Json encode_audio(const AudioComponent& component)
{
    const auto clip = path_utf8(component.clip);
    validate_audio(component, clip);
    return {{"clip", clip},
            {"gain", component.gain},
            {"pitch", component.pitch},
            {"looping", component.looping},
            {"playOnStart", component.play_on_start},
            {"spatial", component.spatial}};
}

void require_component_name(std::string_view name)
{
    if (name.empty()) {
        invalid_field("custom", "contains an empty component name");
    }
}

void validate_player(const PlayerComponent& player)
{
    require_positive(player.collider.radius, "player.radius");
    require_positive(player.collider.half_height, "player.halfHeight");
    require_positive(player.move_speed, "player.moveSpeed");
}

void validate_interactions(const GameplayComponents& components)
{
    if (const auto& control = components.switch_control) {
        if (control->door.empty() ||
            control->door.find('\0') != std::string::npos) {
            invalid_field("switch.door", "must name a door entity");
        }
        require_positive(control->reach, "switch.reach");
    }
    if (const auto& door = components.door) {
        if (!components.physics || components.physics->sensor ||
            components.physics->body_type != PhysicsBodyType::kinematic) {
            invalid_field("door", "requires solid kinematic physics");
        }
        const auto& offset = door->open_offset;
        require_range(offset.x, -max_float, max_float, "door.openOffset");
        require_range(offset.y, -max_float, max_float, "door.openOffset");
        require_range(offset.z, -max_float, max_float, "door.openOffset");
        if (offset == glm::vec3{}) {
            invalid_field("door.openOffset", "must move the door");
        }
        require_positive(door->open_seconds, "door.openSeconds");
    }
    if (const auto& exit = components.scene_exit) {
        if (!components.physics || !components.physics->sensor) {
            invalid_field("sceneExit", "requires sensor physics");
        }
        const auto path = path_utf8(exit->scene);
        if (path.find('\0') != std::string::npos ||
            !exit->scene.has_filename() || exit->scene.filename() == "." ||
            exit->scene.filename() == "..") {
            invalid_field("sceneExit.scene", "must name a scene file");
        }
    }
}

} // namespace

GameplayComponents decode_gameplay_components(const Json& entity)
{
    GameplayComponents components{};
    if (const auto* physics = object_field(entity, "physics")) {
        components.physics = decode_physics(*physics);
    }
    if (const auto* audio = object_field(entity, "audio")) {
        components.audio = decode_audio(*audio);
    }
    if (const auto* player = object_field(entity, "player")) {
        if (components.physics) {
            invalid_field("player", "cannot share an entity with physics");
        }
        PlayerComponent component{};
        component.collider.radius =
            number_field(*player, "radius", component.collider.radius);
        component.collider.half_height =
            number_field(*player, "halfHeight", component.collider.half_height);
        component.move_speed =
            number_field(*player, "moveSpeed", component.move_speed);
        validate_player(component);
        components.player = component;
    }
    if (const auto* custom = object_field(entity, "custom")) {
        for (const auto& [name, value] : custom->items()) {
            require_component_name(name);
            components.custom.emplace(name, value.dump());
        }
    }
    if (const auto* control = object_field(entity, "switch")) {
        auto& component = components.switch_control.emplace();
        component.door = control->value("door", std::string{});
        component.reach = number_field(*control, "reach", component.reach);
    }
    if (const auto* door = object_field(entity, "door")) {
        auto& component = components.door.emplace();
        if (const auto offset = door->find("openOffset");
            offset != door->end()) {
            component.open_offset = vector3(*offset, "door.openOffset");
        }
        component.open_seconds =
            number_field(*door, "openSeconds", component.open_seconds);
    }
    if (const auto* exit = object_field(entity, "sceneExit")) {
        components.scene_exit = SceneExitComponent{
            .scene = path_from_utf8(exit->value("scene", std::string{}))};
    }
    validate_interactions(components);
    return components;
}

void encode_gameplay_components(Json& entity,
                                const GameplayComponents& components)
{
    validate_interactions(components);
    if (components.physics) {
        entity["physics"] = encode_physics(*components.physics);
    }
    if (components.audio) {
        entity["audio"] = encode_audio(*components.audio);
    }
    if (const auto& player = components.player) {
        if (components.physics) {
            invalid_field("player", "cannot share an entity with physics");
        }
        validate_player(*player);
        entity["player"] = {{"radius", player->collider.radius},
                            {"halfHeight", player->collider.half_height},
                            {"moveSpeed", player->move_speed}};
    }
    if (!components.custom.empty()) {
        auto custom = Json::object();
        for (const auto& [name, encoded] : components.custom) {
            require_component_name(name);
            auto value = Json::parse(encoded, nullptr, false);
            if (value.is_discarded()) {
                invalid_field(name, "does not contain valid JSON");
            }
            custom.emplace(name, std::move(value));
        }
        entity["custom"] = std::move(custom);
    }
    if (const auto& control = components.switch_control) {
        entity["switch"] = {{"door", control->door}, {"reach", control->reach}};
    }
    if (const auto& door = components.door) {
        const auto& offset = door->open_offset;
        entity["door"] = {{"openOffset", {offset.x, offset.y, offset.z}},
                          {"openSeconds", door->open_seconds}};
    }
    if (const auto& exit = components.scene_exit) {
        entity["sceneExit"] = {{"scene", path_utf8(exit->scene)}};
    }
}

} // namespace lg::scene
