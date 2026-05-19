#version 450

layout(location = 0) in vec2 inUv;
layout(location = 1) in vec4 inColor;
layout(location = 0) out vec4 outColor;

void main()
{
    const float alpha = smoothstep(0.5, 0.05, length(inUv - vec2(0.5)));
    outColor = vec4(inColor.rgb, inColor.a * alpha);
}
