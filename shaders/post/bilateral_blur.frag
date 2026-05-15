#version 450

layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

void main()
{
    outColor = vec4(vec3(0.75 + 0.25 * inUv.x), 1.0);
}
