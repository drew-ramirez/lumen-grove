#version 450

layout(location = 0) out vec4 outColor;

struct ClothParticle {
    vec4 positionMass;
    vec4 previousPositionPin;
};

layout(std430, set = 0, binding = 0) readonly buffer ClothParticles {
    ClothParticle particles[];
} clothParticles;

layout(push_constant) uniform ClothRenderPushConstants {
    uint particleCount;
    float worldScale;
    float pointSize;
    uint mode;
} renderParams;

void main()
{
    const uint index =
        min(uint(gl_VertexIndex), max(renderParams.particleCount, 1U) - 1U);
    const ClothParticle particle = clothParticles.particles[index];
    const float pinned = particle.previousPositionPin.w > 0.5 ? 1.0 : 0.0;
    const vec2 position =
        particle.positionMass.xy / max(renderParams.worldScale, 0.001);
    outColor = mix(vec4(0.35, 0.78, 1.0, 0.9),
                   vec4(1.0, 0.72, 0.22, 1.0),
                   pinned);
    gl_PointSize = max(renderParams.pointSize, 1.0);
    gl_Position = vec4(position, 0.0, 1.0);
}
