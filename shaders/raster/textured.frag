#version 450

#include "common/lights.glsl"

layout(location = 0) in vec3 inColor;
layout(location = 1) in vec2 inUv;
layout(location = 2) in vec3 inNormal;
layout(location = 3) in vec3 inWorldPosition;
layout(location = 4) in vec4 inTangent;
layout(location = 5) in vec4 inShadowPosition;

layout(set = 0, binding = 1) uniform LightingBlock {
    LightingGpuData lighting;
} lightingData;

layout(set = 0, binding = 0) uniform CameraBlock {
    mat4 view;
    mat4 projection;
    mat4 viewProjection;
    vec4 cameraPosition;
} cameraData;

layout(set = 0, binding = 2) uniform ShadowBlock {
    mat4 lightViewProjection;
    vec4 parameters;
} shadowData;

layout(set = 1, binding = 0) uniform MaterialBlock {
    vec4 baseColor;
    vec4 shading;
} materialData;

layout(set = 1, binding = 1) uniform sampler2D baseColorTexture;
layout(set = 1, binding = 2) uniform sampler2D normalTexture;
layout(set = 0, binding = 3) uniform sampler2D shadowMap;

layout(location = 0) out vec4 outColor;

void buildTangentBasis(out vec3 normal, out vec3 tangent, out vec3 bitangent)
{
    normal = normalize(inNormal);
    tangent = inTangent.xyz - normal * dot(normal, inTangent.xyz);
    if (length(tangent) < 0.0001) {
        vec3 axis = abs(normal.y) < 0.999 ? vec3(0.0, 1.0, 0.0)
                                          : vec3(1.0, 0.0, 0.0);
        tangent = cross(axis, normal);
    }
    tangent = normalize(tangent);
    bitangent = normalize(cross(normal, tangent) * inTangent.w);
}

float sampleShadowVisibility(vec4 shadowPosition)
{
    if (shadowData.parameters.x < 0.5) {
        return 1.0;
    }

    vec3 projected = shadowPosition.xyz / shadowPosition.w;
    if (projected.x < -1.0 || projected.x > 1.0 || projected.y < -1.0 ||
        projected.y > 1.0 || projected.z < 0.0 || projected.z > 1.0) {
        return 1.0;
    }

    vec2 uv = projected.xy * 0.5 + 0.5;
    float closestDepth = texture(shadowMap, uv).r;
    float currentDepth = projected.z - shadowData.parameters.y;
    return currentDepth <= closestDepth ? 1.0 : 0.35;
}

void main()
{
    vec3 geometryNormal;
    vec3 tangent;
    vec3 bitangent;
    buildTangentBasis(geometryNormal, tangent, bitangent);

    vec3 tangentNormal = texture(normalTexture, inUv).xyz * 2.0 - 1.0;
    vec3 normal = normalize(mat3(tangent, bitangent, geometryNormal) *
                            tangentNormal);

    uint debugMode = uint(materialData.shading.z + 0.5);
    if (debugMode == 1U) {
        outColor = vec4(normal * 0.5 + 0.5, 1.0);
        return;
    }
    if (debugMode == 2U) {
        outColor = vec4(tangent * 0.5 + 0.5, 1.0);
        return;
    }
    if (debugMode == 3U) {
        outColor = vec4(bitangent * 0.5 + 0.5, 1.0);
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
    light *= sampleShadowVisibility(inShadowPosition);
    vec4 texel = texture(baseColorTexture, inUv);
    outColor = texel * vec4(inColor * light, 1.0) * materialData.baseColor;
}
