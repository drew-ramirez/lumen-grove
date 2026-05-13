#version 450

#include "common/bindings.glsl"

layout(location = 0) in vec2 inUv;

layout(set = LG_SET_GLOBAL, binding = LG_POST_BINDING_SCENE_COLOR) uniform sampler2D sceneColor;
layout(set = LG_SET_GLOBAL, binding = LG_POST_BINDING_BLOOM_COLOR) uniform sampler2D bloomColor;

layout(push_constant) uniform ToneMapPushConstants {
    float exposure;
    float bloomIntensity;
    int debugMode;
    float padding;
} toneMap;

layout(location = 0) out vec4 outColor;

vec3 filmicReinhard(vec3 color)
{
    vec3 exposed = max(color, vec3(0.0)) * toneMap.exposure;
    return exposed / (vec3(1.0) + exposed);
}

void main()
{
    vec3 hdr = texture(sceneColor, inUv).rgb;
    vec3 bloom = texture(bloomColor, inUv).rgb * toneMap.bloomIntensity;

    if (toneMap.debugMode == 1) {
        outColor = vec4(filmicReinhard(hdr), 1.0);
        return;
    }
    if (toneMap.debugMode == 2) {
        outColor = vec4(filmicReinhard(bloom), 1.0);
        return;
    }

    outColor = vec4(filmicReinhard(hdr + bloom), 1.0);
}
