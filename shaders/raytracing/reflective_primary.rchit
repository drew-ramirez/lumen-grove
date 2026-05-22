#version 460
#extension GL_EXT_ray_tracing : require

layout(set = 0, binding = 0) uniform accelerationStructureEXT sceneTlas;
layout(location = 0) rayPayloadInEXT vec3 payload;
layout(location = 1) rayPayloadEXT vec3 reflectedPayload;

void main()
{
    const vec3 baseColor = vec3(0.9, 0.35, 0.18);
    const vec3 normal = vec3(0.0, 1.0, 0.0);
    const vec3 reflectionDirection = reflect(gl_WorldRayDirectionEXT, normal);
    const vec3 reflectionOrigin =
        gl_WorldRayOriginEXT + gl_WorldRayDirectionEXT * gl_HitTEXT +
        normal * 0.001;

    reflectedPayload = vec3(0.03, 0.05, 0.09);
    traceRayEXT(sceneTlas,
                gl_RayFlagsOpaqueEXT,
                0xFF,
                0,
                0,
                1,
                reflectionOrigin,
                0.001,
                reflectionDirection,
                100.0,
                1);

    payload = mix(baseColor, reflectedPayload, 0.35);
}
