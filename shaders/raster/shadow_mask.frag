#version 450

#include "common/bindings.glsl"

layout(location = 0) in vec2 inUv;

layout(set = LG_SET_MATERIAL, binding = LG_BINDING_MATERIAL_DATA) uniform MaterialBlock {
    vec4 baseColor;
    vec4 pbrFactors;
    vec4 emissive;
    vec4 iblParameters;
    vec4 materialControls;
} materialData;
layout(set = LG_SET_MATERIAL, binding = LG_BINDING_BASE_COLOR_TEXTURE) uniform sampler2D baseColorTexture;

void main()
{
    float opacity = texture(baseColorTexture, inUv).a * materialData.baseColor.a;
    if (opacity < materialData.materialControls.y) {
        discard;
    }
}
