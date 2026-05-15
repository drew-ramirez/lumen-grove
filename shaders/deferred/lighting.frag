#version 450

layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

void main()
{
    vec3 debugColor = vec3(inUv, 1.0 - inUv.x);
    outColor = vec4(debugColor, 1.0);
}
