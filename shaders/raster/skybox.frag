#version 450

#include "common/bindings.glsl"

layout(location = 0) in vec2 inNdc;

layout(set = LG_SET_GLOBAL, binding = LG_BINDING_CAMERA) uniform CameraBlock {
    mat4 view;
    mat4 projection;
    mat4 viewProjection;
    vec4 cameraPosition;
} cameraData;

layout(set = LG_SET_MATERIAL, binding = LG_POST_BINDING_SOURCE_COLOR) uniform samplerCube environmentMap;

layout(location = 0) out vec4 outColor;

void main()
{
    vec4 viewPosition = inverse(cameraData.projection) * vec4(inNdc, 1.0, 1.0);
    vec3 viewDirection = normalize(viewPosition.xyz / viewPosition.w);
    vec3 worldDirection = transpose(mat3(cameraData.view)) * viewDirection;
    outColor = vec4(texture(environmentMap, worldDirection).rgb, 1.0);
}
