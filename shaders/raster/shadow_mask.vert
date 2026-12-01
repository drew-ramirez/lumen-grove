#version 450

layout(location = 0) in vec3 inPosition;
layout(location = 3) in vec2 inUv;
layout(location = 0) out vec2 outUv;

layout(push_constant) uniform ShadowPushConstants {
    mat4 lightViewProjection;
    mat4 model;
} shadowData;

void main()
{
    outUv = inUv;
    gl_Position = shadowData.lightViewProjection * shadowData.model *
                  vec4(inPosition, 1.0);
}
