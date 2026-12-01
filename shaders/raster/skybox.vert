#version 450

#include "common/bindings.glsl"

layout(location = 0) out vec2 outNdc;

void main()
{
    vec2 position = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
    outNdc = position * 2.0 - 1.0;
    gl_Position = vec4(outNdc, 0.0, 1.0);
}
