#version 450

layout(location = 0) out vec2 outUv;
layout(location = 1) out vec4 outColor;

const vec2 kCorners[6] = vec2[](
    vec2(-1.0, -1.0),
    vec2(1.0, -1.0),
    vec2(1.0, 1.0),
    vec2(-1.0, -1.0),
    vec2(1.0, 1.0),
    vec2(-1.0, 1.0));

void main()
{
    vec2 corner = kCorners[gl_VertexIndex % 6];
    outUv = corner * 0.5 + 0.5;
    outColor = vec4(1.0, 0.55, 0.15, 1.0);
    gl_Position = vec4(corner * 0.1, 0.0, 1.0);
}
