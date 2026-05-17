#version 450

layout(location = 0) out vec2 outUv;
layout(location = 1) out vec4 outColor;

// std430 GpuParticle:
// vec4 position_lifetime, vec4 velocity_size, vec4 color, 48-byte stride.
struct Particle {
    vec4 positionLifetime;
    vec4 velocitySize;
    vec4 color;
};

layout(std430, set = 0, binding = 0) readonly buffer ParticleBuffer {
    Particle particles[];
} particleBuffer;

layout(push_constant) uniform ParticleRenderPushConstants {
    uint particleCount;
    float viewportAspect;
    float worldScale;
    float alphaScale;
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
    vec2 corner = kCorners[gl_VertexIndex % 6];
    uint particleIndex = min(uint(gl_InstanceIndex),
                             max(renderParams.particleCount, 1U) - 1U);
    Particle particle = particleBuffer.particles[particleIndex];
    float alive = particle.positionLifetime.w > 0.0 ? 1.0 : 0.0;
    float aspect = max(renderParams.viewportAspect, 0.001);
    float worldScale = max(renderParams.worldScale, 0.001);
    vec2 center = particle.positionLifetime.xy / worldScale;
    center.y -= 0.35;
    float size = max(particle.velocitySize.w, 0.004) * 3.0;

    outUv = corner * 0.5 + 0.5;
    outColor =
        vec4(particle.color.rgb, particle.color.a * alive *
                                     max(renderParams.alphaScale, 0.0));
    vec2 billboard = center + vec2(corner.x / aspect, corner.y) * size;
    gl_Position = vec4(billboard, 0.0, 1.0);
}
