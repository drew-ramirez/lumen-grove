#version 450

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inColor;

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

void main()
{
    gl_Position =
        cameraData.viewProjection * objectData.model * vec4(inPosition, 1.0);
    outColor = inColor;
}
