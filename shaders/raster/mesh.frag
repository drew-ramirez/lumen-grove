#version 450

layout(location = 0) in vec3 inColor;

layout(set = 1, binding = 0) uniform MaterialBlock {
    vec4 baseColor;
} materialData;

layout(location = 0) out vec4 outColor;

void main()
{
    outColor = vec4(inColor, 1.0) * materialData.baseColor;
}
