#version 450

layout(location = 0) in vec3 inColor;
layout(location = 1) in vec2 inUv;
layout(location = 2) in vec3 inNormal;

layout(set = 1, binding = 0) uniform MaterialBlock {
    vec4 baseColor;
} materialData;

layout(set = 1, binding = 1) uniform sampler2D baseColorTexture;

layout(location = 0) out vec4 outColor;

void main()
{
    vec3 normal = normalize(inNormal);
    float directional = max(dot(normal, normalize(vec3(0.35, 0.8, 0.45))), 0.0);
    float light = 0.45 + directional * 0.55;
    vec4 texel = texture(baseColorTexture, inUv);
    outColor = texel * vec4(inColor * light, 1.0) * materialData.baseColor;
}
