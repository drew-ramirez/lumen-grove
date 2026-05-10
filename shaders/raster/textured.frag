#version 450

#include "common/lights.glsl"

layout(location = 0) in vec3 inColor;
layout(location = 1) in vec2 inUv;
layout(location = 2) in vec3 inNormal;
layout(location = 3) in vec3 inWorldPosition;

layout(set = 0, binding = 1) uniform LightingBlock {
    LightingGpuData lighting;
} lightingData;

layout(set = 1, binding = 0) uniform MaterialBlock {
    vec4 baseColor;
} materialData;

layout(set = 1, binding = 1) uniform sampler2D baseColorTexture;

layout(location = 0) out vec4 outColor;

void main()
{
    vec3 normal = normalize(inNormal);
    vec3 light = evaluateUploadedLighting(
        lightingData.lighting, normal, inWorldPosition);
    vec4 texel = texture(baseColorTexture, inUv);
    outColor = texel * vec4(inColor * light, 1.0) * materialData.baseColor;
}
