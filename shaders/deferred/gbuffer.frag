#version 450

layout(location = 0) in vec3 inColor;
layout(location = 1) in vec2 inUv;
layout(location = 2) in vec3 inNormal;

layout(location = 0) out vec4 outNormal;
layout(location = 1) out vec4 outBaseColor;
layout(location = 2) out vec4 outMaterial;
layout(location = 3) out vec4 outEmissive;

void main()
{
    vec3 normal = normalize(inNormal) * 0.5 + 0.5;
    outNormal = vec4(normal, 1.0);
    outBaseColor = vec4(inColor, 1.0);
    outMaterial = vec4(0.0, 0.55, 1.0, 1.0);
    outEmissive = vec4(fract(inUv), 0.0, 1.0);
}
