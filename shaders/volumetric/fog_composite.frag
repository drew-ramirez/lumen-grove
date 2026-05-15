#version 450

layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

void main()
{
    vec3 fogColor = mix(vec3(0.05, 0.06, 0.07), vec3(0.45, 0.55, 0.62), inUv.y);
    outColor = vec4(fogColor, 1.0);
}
