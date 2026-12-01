#version 450

#include "common/bindings.glsl"

layout(location = 0) in vec2 inUv;

layout(set = LG_SET_GLOBAL, binding = LG_POST_BINDING_SCENE_COLOR) uniform sampler2D sceneColor;
layout(set = LG_SET_GLOBAL, binding = LG_POST_BINDING_BLOOM_COLOR) uniform sampler2D bloomColor;

layout(push_constant) uniform ToneMapPushConstants {
    float exposure;
    float bloomIntensity;
    int debugMode;
    uint encodeSrgb;
} toneMap;

layout(location = 0) out vec4 outColor;

vec3 pbrNeutral(vec3 color)
{
    const float fresnel = 0.04;
    const float compressionStart = 0.8 - fresnel;
    float darkest = min(color.r, min(color.g, color.b));
    float offset = darkest <= 2.0 * fresnel
        ? darkest * (1.0 - darkest / (4.0 * fresnel))
        : fresnel;
    vec3 corrected = color - offset;
    float peak = max(corrected.r, max(corrected.g, corrected.b));
    if (peak <= compressionStart) {
        return corrected;
    }

    float headroom = 1.0 - compressionStart;
    float mappedPeak = 1.0 - headroom * headroom
                            / (peak + 1.0 - 2.0 * compressionStart);
    float chroma = 1.0 / (1.0 + 0.15 * (peak - mappedPeak));
    return mix(vec3(mappedPeak), corrected * (mappedPeak / peak), chroma);
}

vec3 linearToSrgb(vec3 color)
{
    vec3 nonlinear = 1.055 * pow(color, vec3(1.0 / 2.4)) - 0.055;
    return mix(nonlinear, 12.92 * color, lessThanEqual(color, vec3(0.0031308)));
}

void main()
{
    vec3 hdr = texture(sceneColor, inUv).rgb;
    vec3 bloom = texture(bloomColor, inUv).rgb * toneMap.bloomIntensity;

    vec3 inputColor = hdr + bloom;
    if (toneMap.debugMode == 1) {
        inputColor = hdr;
    } else if (toneMap.debugMode == 2) {
        inputColor = bloom;
    }
    vec3 color = pbrNeutral(max(inputColor, vec3(0.0)) * toneMap.exposure);
    outColor = vec4(toneMap.encodeSrgb != 0u ? linearToSrgb(color) : color, 1.0);
}
