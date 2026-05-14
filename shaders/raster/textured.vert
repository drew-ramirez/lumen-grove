#version 450

#include "common/bindings.glsl"

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inColor;
layout(location = 2) in vec3 inNormal;
layout(location = 3) in vec2 inUv;
layout(location = 4) in vec4 inTangent;

layout(set = LG_SET_GLOBAL, binding = LG_BINDING_CAMERA) uniform CameraBlock {
    mat4 view;
    mat4 projection;
    mat4 viewProjection;
    vec4 cameraPosition;
} cameraData;

layout(set = LG_SET_GLOBAL, binding = LG_BINDING_SHADOW_DATA) uniform ShadowBlock {
    mat4 lightViewProjection;
    vec4 parameters;
} shadowData;

layout(push_constant) uniform ObjectPushConstants {
    mat4 model;
} objectData;

layout(location = 0) out vec3 outColor;
layout(location = 1) out vec2 outUv;
layout(location = 2) out vec3 outNormal;
layout(location = 3) out vec3 outWorldPosition;
layout(location = 4) out vec4 outTangent;
layout(location = 5) out vec4 outShadowPosition;

void main()
{
    vec4 worldPosition = objectData.model * vec4(inPosition, 1.0);
    mat3 normalMatrix = mat3(transpose(inverse(objectData.model)));
    gl_Position = cameraData.viewProjection * worldPosition;
    outColor = inColor;
    outUv = inUv;
    outNormal = normalMatrix * inNormal;
    outWorldPosition = worldPosition.xyz;
    outTangent = vec4(mat3(objectData.model) * inTangent.xyz, inTangent.w);
    outShadowPosition = shadowData.lightViewProjection * worldPosition;
}
