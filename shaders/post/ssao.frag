#version 450

layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

void main()
{
    float vignette = smoothstep(0.9, 0.2, length(inUv - vec2(0.5)));
    outColor = vec4(vec3(vignette), 1.0);
}
