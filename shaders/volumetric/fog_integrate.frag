#version 450

layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

void main()
{
    float fog = smoothstep(0.0, 1.0, inUv.y);
    outColor = vec4(vec3(fog), fog);
}
