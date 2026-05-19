#version 450

layout(location = 0) in vec4 inColor;
layout(location = 0) out vec4 outColor;

void main()
{
    const vec2 local = gl_PointCoord - vec2(0.5);
    const float alpha = smoothstep(0.5, 0.2, length(local));
    outColor = vec4(inColor.rgb, inColor.a * alpha);
}
