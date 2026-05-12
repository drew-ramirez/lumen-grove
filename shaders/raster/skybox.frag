#version 450

layout(location = 0) in vec2 inNdc;

layout(set = 0, binding = 0) uniform CameraBlock {
    mat4 view;
    mat4 projection;
    mat4 viewProjection;
    vec4 cameraPosition;
} cameraData;

layout(set = 1, binding = 0) uniform samplerCube environmentMap;

layout(location = 0) out vec4 outColor;

void main()
{
    vec4 viewPosition = inverse(cameraData.projection) * vec4(inNdc, 1.0, 1.0);
    vec3 viewDirection = normalize(viewPosition.xyz / viewPosition.w);
    vec3 worldDirection = transpose(mat3(cameraData.view)) * viewDirection;
    outColor = vec4(texture(environmentMap, worldDirection).rgb, 1.0);
}
