#version 450

layout(location = 0) in vec3 inPosition;

layout(push_constant) uniform CascadePushConstants {
    mat4 lightViewProjection;
    mat4 model;
} cascadeData;

void main()
{
    gl_Position = cascadeData.lightViewProjection * cascadeData.model *
                  vec4(inPosition, 1.0);
}
