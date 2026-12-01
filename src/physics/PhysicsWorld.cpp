#include "physics/PhysicsWorld.hpp"

#include <Jolt/Jolt.h>

#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/RegisterTypes.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <utility>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>

namespace lg::physics {
namespace {

constexpr JPH::ObjectLayer stationary = 0;
constexpr JPH::ObjectLayer moving = 1;

struct JoltRuntime {
    JoltRuntime()
    {
        JPH::RegisterDefaultAllocator();
        JPH::Factory::sInstance = new JPH::Factory();
        JPH::RegisterTypes();
    }

    ~JoltRuntime()
    {
        JPH::UnregisterTypes();
        delete JPH::Factory::sInstance;
        JPH::Factory::sInstance = nullptr;
    }
};

class BroadPhaseLayers final : public JPH::BroadPhaseLayerInterface {
  public:
    JPH::uint GetNumBroadPhaseLayers() const override
    {
        return 2;
    }
    JPH::BroadPhaseLayer
    GetBroadPhaseLayer(JPH::ObjectLayer layer) const override
    {
        return JPH::BroadPhaseLayer{
            static_cast<JPH::BroadPhaseLayer::Type>(layer)};
    }
#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
    const char*
    GetBroadPhaseLayerName(JPH::BroadPhaseLayer layer) const override
    {
        return layer.GetValue() == stationary ? "Static" : "Moving";
    }
#endif
};

class ObjectPairs final : public JPH::ObjectLayerPairFilter {
  public:
    bool ShouldCollide(JPH::ObjectLayer first,
                       JPH::ObjectLayer second) const override
    {
        return first == moving || second == moving;
    }
};

class BroadPhasePairs final : public JPH::ObjectVsBroadPhaseLayerFilter {
  public:
    bool ShouldCollide(JPH::ObjectLayer object,
                       JPH::BroadPhaseLayer layer) const override
    {
        return object == moving || layer.GetValue() == moving;
    }
};

struct Pose {
    glm::vec3 position{};
    glm::quat orientation{1.0F, 0.0F, 0.0F, 0.0F};
};

struct BodyTransform {
    Pose pose{};
    glm::mat3 stretch{1.0F};
    glm::vec3 size{1.0F};
};

[[nodiscard]] bool finite(glm::vec3 value)
{
    return std::isfinite(value.x) && std::isfinite(value.y) &&
           std::isfinite(value.z);
}

[[nodiscard]] BodyTransform decompose(const glm::mat4& matrix)
{
    const glm::mat3 linear{matrix};
    const glm::vec3 size{
        glm::length(linear[0]), glm::length(linear[1]), glm::length(linear[2])};
    const glm::vec3 position{matrix[3]};
    if (!finite(size) || !finite(position) ||
        glm::any(glm::lessThanEqual(size, glm::vec3{0.0F}))) {
        throw std::runtime_error(
            "A physics body has an invalid world transform.");
    }
    const auto x = linear[0] / size.x;
    const auto vertical = linear[1] - glm::dot(linear[1], x) * x;
    const float vertical_length = glm::length(vertical);
    if (!std::isfinite(vertical_length) || vertical_length <= 0.0F) {
        throw std::runtime_error(
            "A physics body has a degenerate world basis.");
    }
    const auto y = vertical / vertical_length;
    const glm::mat3 basis{x, y, glm::cross(x, y)};
    return BodyTransform{
        .pose = {position, glm::normalize(glm::quat_cast(basis))},
        .stretch = glm::transpose(basis) * linear,
        .size = size,
    };
}

[[nodiscard]] glm::mat4 world_matrix(const Pose& pose, const glm::mat3& stretch)
{
    glm::mat4 matrix{glm::mat3_cast(pose.orientation) * stretch};
    matrix[3] = glm::vec4{pose.position, 1.0F};
    return matrix;
}

[[nodiscard]] JPH::RVec3 jolt_position(glm::vec3 value)
{
    return {value.x, value.y, value.z};
}

[[nodiscard]] JPH::Quat jolt_rotation(glm::quat value)
{
    return {value.x, value.y, value.z, value.w};
}

[[nodiscard]] JPH::EMotionType motion_type(scene::PhysicsBodyType type)
{
    switch (type) {
    case scene::PhysicsBodyType::static_body:
        return JPH::EMotionType::Static;
    case scene::PhysicsBodyType::kinematic:
        return JPH::EMotionType::Kinematic;
    case scene::PhysicsBodyType::dynamic:
        return JPH::EMotionType::Dynamic;
    }
    throw std::invalid_argument("Unknown physics body motion type.");
}

[[nodiscard]] JPH::RefConst<JPH::Shape>
make_shape(const scene::PhysicsCollider& collider, glm::vec3 scale)
{
    return std::visit(
        [scale](const auto& shape) -> JPH::RefConst<JPH::Shape> {
            using Shape = std::decay_t<decltype(shape)>;
            if constexpr (std::is_same_v<Shape, scene::BoxCollider>) {
                const auto size = scale * shape.half_extents;
                if (!finite(size) ||
                    std::min({size.x, size.y, size.z}) <= 0.0F) {
                    throw std::invalid_argument(
                        "Physics box has invalid half extents.");
                }
                const float bevel =
                    std::min(0.05F, 0.5F * std::min({size.x, size.y, size.z}));
                return new JPH::BoxShape(JPH::Vec3{size.x, size.y, size.z},
                                         bevel);
            } else if constexpr (std::is_same_v<Shape, scene::SphereCollider>) {
                const float radius =
                    shape.radius * std::max({scale.x, scale.y, scale.z});
                if (!std::isfinite(radius) || radius <= 0.0F) {
                    throw std::invalid_argument(
                        "Physics sphere has an invalid radius.");
                }
                return new JPH::SphereShape(radius);
            } else {
                const float radius = shape.radius * std::max(scale.x, scale.z);
                const float half_height = shape.half_height * scale.y;
                if (!std::isfinite(radius) || !std::isfinite(half_height) ||
                    radius <= 0.0F || half_height < 0.0F) {
                    throw std::invalid_argument(
                        "Physics capsule has invalid dimensions.");
                }
                if (half_height == 0.0F) {
                    return new JPH::SphereShape(radius);
                }
                return new JPH::CapsuleShape(half_height, radius);
            }
        },
        collider);
}

[[nodiscard]] int physics_workers()
{
    const auto available = std::thread::hardware_concurrency();
    return static_cast<int>(available > 1 ? std::min(available - 1, 4U) : 1U);
}

} // namespace

struct PhysicsWorld::Impl {
    struct Body {
        scene::EntityId entity{};
        std::size_t scene_index{0};
        JPH::BodyID id{};
        JPH::EMotionType motion{JPH::EMotionType::Static};
        glm::mat3 stretch{1.0F};
        Pose previous{};
        Pose current{};
    };

    explicit Impl(std::uint32_t count)
        : jobs{
              JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers, physics_workers()}
    {
        bodies.reserve(count);
        system.Init(count,
                    0,
                    std::max(1024U, count * 16U),
                    std::max(1024U, count * 8U),
                    broad_phases,
                    broad_pairs,
                    object_pairs);
    }

    ~Impl()
    {
        auto& interface = system.GetBodyInterface();
        for (const auto& body : bodies) {
            interface.RemoveBody(body.id);
            interface.DestroyBody(body.id);
        }
    }

    void spawn(scene::EntityId entity,
               std::size_t index,
               const scene::PhysicsComponent& component,
               const glm::mat4& matrix)
    {
        const auto transform = decompose(matrix);
        const auto shape = make_shape(component.collider, transform.size);
        const auto motion = motion_type(component.body_type);
        JPH::BodyCreationSettings settings{
            shape.GetPtr(),
            jolt_position(transform.pose.position),
            jolt_rotation(transform.pose.orientation),
            motion,
            motion == JPH::EMotionType::Static ? stationary : moving,
        };
        settings.mFriction = component.friction;
        settings.mRestitution = component.restitution;
        settings.mIsSensor = component.sensor;
        if (motion == JPH::EMotionType::Dynamic) {
            if (!std::isfinite(component.mass) || component.mass <= 0.0F) {
                throw std::invalid_argument(
                    "Dynamic physics bodies require a positive mass.");
            }
            settings.mOverrideMassProperties =
                JPH::EOverrideMassProperties::CalculateInertia;
            settings.mMassPropertiesOverride.mMass = component.mass;
        }
        const auto id = system.GetBodyInterface().CreateAndAddBody(
            settings,
            motion == JPH::EMotionType::Static ? JPH::EActivation::DontActivate
                                               : JPH::EActivation::Activate);
        if (id.IsInvalid()) {
            throw std::runtime_error("Jolt could not create a scene body.");
        }
        bodies.push_back({entity,
                          index,
                          id,
                          motion,
                          transform.stretch,
                          transform.pose,
                          transform.pose});
    }

    [[nodiscard]] std::vector<scene::WorldTransform>
    transforms(float alpha, bool include_kinematics) const
    {
        std::vector<scene::WorldTransform> result;
        result.reserve(bodies.size());
        for (const auto& body : bodies) {
            if (include_kinematics ||
                body.motion != JPH::EMotionType::Kinematic) {
                const Pose pose{
                    .position = glm::mix(
                        body.previous.position, body.current.position, alpha),
                    .orientation =
                        glm::normalize(glm::slerp(body.previous.orientation,
                                                  body.current.orientation,
                                                  alpha)),
                };
                result.push_back(
                    {body.entity, world_matrix(pose, body.stretch)});
            }
        }
        return result;
    }

    BroadPhaseLayers broad_phases;
    BroadPhasePairs broad_pairs;
    ObjectPairs object_pairs;
    JPH::TempAllocatorMalloc scratch;
    JPH::JobSystemThreadPool jobs;
    JPH::PhysicsSystem system;
    std::vector<Body> bodies;
};

PhysicsWorld::PhysicsWorld() noexcept = default;
PhysicsWorld::~PhysicsWorld() = default;
PhysicsWorld::PhysicsWorld(PhysicsWorld&&) noexcept = default;
PhysicsWorld& PhysicsWorld::operator=(PhysicsWorld&&) noexcept = default;

PhysicsWorld::PhysicsWorld(const scene::SceneWorld& scene,
                           double elapsed_seconds)
{
    const auto entities = scene.renderables();
    const auto count = std::ranges::count_if(entities, [](const auto& entity) {
        return entity.gameplay.physics.has_value();
    });
    if (count == 0) {
        return;
    }
    if (static_cast<std::uint64_t>(count) > JPH::BodyID::cMaxBodyIndex) {
        throw std::runtime_error("Scene exceeds the Jolt body limit.");
    }
    static const JoltRuntime runtime;
    auto candidate = std::make_unique<Impl>(static_cast<std::uint32_t>(count));
    const auto matrices = scene.world_matrices(elapsed_seconds);
    for (std::size_t i = 0; i < entities.size(); ++i) {
        if (const auto& physics = entities[i].gameplay.physics) {
            candidate->spawn(entities[i].id, i, *physics, matrices[i]);
        }
    }
    candidate->system.OptimizeBroadPhase();
    impl_ = std::move(candidate);
}

void PhysicsWorld::step(const scene::SceneWorld& scene,
                        double elapsed_seconds,
                        double timestep)
{
    if (!impl_) {
        return;
    }
    const auto delta = static_cast<float>(timestep);
    if (!std::isfinite(delta) || delta <= 0.0F) {
        throw std::invalid_argument(
            "Physics tick duration must be finite and positive.");
    }
    auto& interface = impl_->system.GetBodyInterface();
    const auto has_kinematics =
        std::ranges::any_of(impl_->bodies, [](const auto& body) {
            return body.motion == JPH::EMotionType::Kinematic;
        });
    if (has_kinematics) {
        const auto current = impl_->transforms(1.0F, false);
        const auto authored = scene.world_matrices(elapsed_seconds, current);
        for (const auto& body : impl_->bodies) {
            if (body.motion == JPH::EMotionType::Kinematic &&
                body.scene_index < authored.size() &&
                scene.renderables()[body.scene_index].id == body.entity) {
                const auto pose = decompose(authored[body.scene_index]).pose;
                interface.MoveKinematic(body.id,
                                        jolt_position(pose.position),
                                        jolt_rotation(pose.orientation),
                                        delta);
            }
        }
    }
    if (impl_->system.Update(delta, 1, &impl_->scratch, &impl_->jobs) !=
        JPH::EPhysicsUpdateError::None) {
        throw std::runtime_error("Jolt could not complete the physics tick.");
    }
    for (auto& body : impl_->bodies) {
        JPH::RVec3 position;
        JPH::Quat orientation;
        interface.GetPositionAndRotation(body.id, position, orientation);
        body.previous = body.current;
        body.current = {
            .position = {static_cast<float>(position.GetX()),
                         static_cast<float>(position.GetY()),
                         static_cast<float>(position.GetZ())},
            .orientation = {orientation.GetW(),
                            orientation.GetX(),
                            orientation.GetY(),
                            orientation.GetZ()},
        };
    }
}

std::vector<scene::WorldTransform>
PhysicsWorld::transforms(double interpolation) const
{
    const auto alpha =
        std::isfinite(interpolation)
            ? static_cast<float>(std::clamp(interpolation, 0.0, 1.0))
            : 1.0F;
    return impl_ ? impl_->transforms(alpha, true)
                 : std::vector<scene::WorldTransform>{};
}

std::size_t PhysicsWorld::body_count() const noexcept
{
    return impl_ ? impl_->bodies.size() : 0;
}

} // namespace lg::physics
