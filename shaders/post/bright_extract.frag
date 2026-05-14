#version 450

#include "common/bindings.glsl"

layout(location = 0) in vec2 inUv;

layout(set = LG_SET_GLOBAL, binding = LG_POST_BINDING_SOURCE_COLOR) uniform sampler2D sourceColor;

layout(push_constant) uniform BloomPushConstants {
    float threshold;
    float enabled;
    float unused0;
    float unused1;
} bloom;

layout(location = 0) out vec4 outColor;

void main()
{
    if (bloom.enabled < 0.5) {
        outColor = vec4(0.0);
        return;
    }

    vec3 hdr = texture(sourceColor, inUv).rgb;
    float luminance = dot(hdr, vec3(0.2126, 0.7152, 0.0722));
    float contribution = max(luminance - bloom.threshold, 0.0) /
                         max(luminance, 0.0001);
    outColor = vec4(hdr * contribution, 1.0);
}
