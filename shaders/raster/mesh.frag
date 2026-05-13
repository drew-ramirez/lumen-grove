#version 450

#include "common/bindings.glsl"

layout(location = 0) in vec3 inColor;

layout(set = LG_SET_MATERIAL, binding = LG_BINDING_MATERIAL_DATA) uniform MaterialBlock {
    vec4 baseColor;
} materialData;

layout(location = 0) out vec4 outColor;

void main()
{
    outColor = vec4(inColor, 1.0) * materialData.baseColor;
}
