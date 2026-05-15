#version 450

#include "common/bindings.glsl"

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inColor;
layout(location = 2) in vec3 inNormal;
layout(location = 3) in vec2 inUv;

layout(set = LG_SET_GLOBAL, binding = LG_BINDING_CAMERA) uniform CameraBlock {
    mat4 view;
    mat4 projection;
    mat4 viewProjection;
    vec4 cameraPosition;
} cameraData;

layout(push_constant) uniform ObjectPushConstants {
    mat4 model;
} objectData;

layout(location = 0) out vec3 outColor;
layout(location = 1) out vec2 outUv;
layout(location = 2) out vec3 outNormal;

void main()
{
    vec4 worldPosition = objectData.model * vec4(inPosition, 1.0);
    outColor = inColor;
    outUv = inUv;
    outNormal = mat3(transpose(inverse(objectData.model))) * inNormal;
    gl_Position = cameraData.viewProjection * worldPosition;
}
