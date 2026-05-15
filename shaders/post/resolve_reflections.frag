#version 450

layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

void main()
{
    vec3 skyFallback = mix(vec3(0.04, 0.05, 0.08), vec3(0.3, 0.45, 0.7), inUv.y);
    outColor = vec4(skyFallback, 1.0);
}
