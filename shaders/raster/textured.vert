#version 450

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inColor;
layout(location = 2) in vec3 inNormal;
layout(location = 3) in vec2 inUv;
layout(location = 4) in vec4 inTangent;

layout(set = 0, binding = 0) uniform CameraBlock {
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
layout(location = 3) out vec3 outWorldPosition;

void main()
{
    vec4 worldPosition = objectData.model * vec4(inPosition, 1.0);
    gl_Position = cameraData.viewProjection * worldPosition;
    outColor = inColor;
    outUv = inUv;
    outNormal = mat3(transpose(inverse(objectData.model))) * inNormal;
    outWorldPosition = worldPosition.xyz;
}
