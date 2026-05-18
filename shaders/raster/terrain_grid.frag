#version 450

layout(location = 0) in vec2 inUv;
layout(location = 1) in vec3 inNormal;
layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 1) uniform sampler2D normalMap;

void main()
{
    const vec3 normal = texture(normalMap, inUv).xyz * 2.0 - 1.0;
    const vec3 lightDirection = normalize(vec3(0.3, 0.8, 0.4));
    const float light =
        clamp(dot(normalize(normal + inNormal), lightDirection), 0.15, 1.0);
    outColor = vec4(vec3(0.18, 0.48, 0.24) * light, 1.0);
}
