#version 450

#include "common/bindings.glsl"

layout(location = 0) in vec2 inUv;

layout(set = LG_SET_GLOBAL, binding = LG_POST_BINDING_SOURCE_COLOR) uniform sampler2D sourceColor;

layout(push_constant) uniform BlurPushConstants {
    vec2 texelStep;
    float radius;
    float unused0;
} blur;

layout(location = 0) out vec4 outColor;

void main()
{
    vec2 stepSize = blur.texelStep * max(blur.radius, 0.5);
    vec3 color = texture(sourceColor, inUv).rgb * 0.227027;
    color += texture(sourceColor, inUv + stepSize * 1.384615).rgb * 0.316216;
    color += texture(sourceColor, inUv - stepSize * 1.384615).rgb * 0.316216;
    color += texture(sourceColor, inUv + stepSize * 3.230769).rgb * 0.070270;
    color += texture(sourceColor, inUv - stepSize * 3.230769).rgb * 0.070270;
    outColor = vec4(color, 1.0);
}
