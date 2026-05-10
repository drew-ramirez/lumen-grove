#version 450

#include "common/lights.glsl"

layout(location = 0) in vec3 inColor;
layout(location = 1) in vec2 inUv;
layout(location = 2) in vec3 inNormal;
layout(location = 3) in vec3 inWorldPosition;

layout(set = 0, binding = 1) uniform LightingBlock {
    LightingGpuData lighting;
} lightingData;

layout(set = 0, binding = 0) uniform CameraBlock {
    mat4 view;
    mat4 projection;
    mat4 viewProjection;
    vec4 cameraPosition;
} cameraData;

layout(set = 1, binding = 0) uniform MaterialBlock {
    vec4 baseColor;
    vec4 shading;
} materialData;

layout(set = 1, binding = 1) uniform sampler2D baseColorTexture;

layout(location = 0) out vec4 outColor;

void main()
{
    vec3 normal = normalize(inNormal);
    if (uint(materialData.shading.z + 0.5) == 1U) {
        outColor = vec4(normal * 0.5 + 0.5, 1.0);
        return;
    }

    vec3 viewDirection = cameraData.cameraPosition.xyz - inWorldPosition;
    vec3 light = evaluateUploadedLighting(
        lightingData.lighting,
        normal,
        inWorldPosition,
        viewDirection,
        materialData.shading.x,
        materialData.shading.y);
    vec4 texel = texture(baseColorTexture, inUv);
    outColor = texel * vec4(inColor * light, 1.0) * materialData.baseColor;
}
