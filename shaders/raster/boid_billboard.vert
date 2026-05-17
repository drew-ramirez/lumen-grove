#version 450

layout(location = 0) out vec2 outUv;
layout(location = 1) out vec4 outColor;

struct BoidAgent {
    vec4 position;
    vec4 velocity;
};

layout(std430, set = 0, binding = 0) readonly buffer BoidBuffer {
    BoidAgent boids[];
} boidBuffer;

layout(push_constant) uniform BoidRenderPushConstants {
    uint boidCount;
    float viewportAspect;
    float worldScale;
    float sizeScale;
} renderParams;

const vec2 kCorners[6] = vec2[](
    vec2(-1.0, -1.0),
    vec2(1.0, -1.0),
    vec2(1.0, 1.0),
    vec2(-1.0, -1.0),
    vec2(1.0, 1.0),
    vec2(-1.0, 1.0));

void main()
{
    const vec2 corner = kCorners[gl_VertexIndex % 6];
    const uint boidIndex = min(uint(gl_InstanceIndex),
                               max(renderParams.boidCount, 1U) - 1U);
    const BoidAgent boid = boidBuffer.boids[boidIndex];
    const float aspect = max(renderParams.viewportAspect, 0.001);
    const float worldScale = max(renderParams.worldScale, 0.001);
    const vec2 center = boid.position.xy / worldScale;
    const float speed = length(boid.velocity.xyz);
    const float size = max(renderParams.sizeScale, 0.001) *
                       (0.65 + min(speed, 8.0) * 0.08);

    outUv = corner * 0.5 + 0.5;
    outColor = vec4(0.2 + speed * 0.05, 0.75, 1.0, 0.78);
    const vec2 billboard = center + vec2(corner.x / aspect, corner.y) * size;
    gl_Position = vec4(billboard, 0.0, 1.0);
}
