#version 450

#include "common/bindings.glsl"

layout(location = 0) out vec3 outColor;

vec2 positions[3] = vec2[](
    vec2(0.0, -0.55),
    vec2(0.55, 0.45),
    vec2(-0.55, 0.45)
);

vec3 colors[3] = vec3[](
    vec3(0.95, 0.18, 0.16),
    vec3(0.12, 0.74, 0.35),
    vec3(0.15, 0.38, 0.96)
);

void main()
{
    gl_Position = vec4(positions[gl_VertexIndex], 0.0, 1.0);
    outColor = colors[gl_VertexIndex];
}
