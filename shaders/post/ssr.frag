#version 450

layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

void main()
{
    float hitMask = step(0.15, inUv.x) * step(inUv.x, 0.85);
    outColor = vec4(hitMask, float(gl_FragCoord.x), 0.0, 1.0);
}
