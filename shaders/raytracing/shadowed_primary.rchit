#version 460
#extension GL_EXT_ray_tracing : require

layout(set = 0, binding = 0) uniform accelerationStructureEXT sceneTlas;
layout(location = 0) rayPayloadInEXT vec3 payload;
layout(location = 1) rayPayloadEXT float shadowVisibility;

void main()
{
    const vec3 baseColor = vec3(0.9, 0.35, 0.18);
    const vec3 lightDirection = normalize(vec3(0.45, -1.0, 0.35));
    const vec3 shadowOrigin =
        gl_WorldRayOriginEXT + gl_WorldRayDirectionEXT * gl_HitTEXT -
        lightDirection * 0.001;

    shadowVisibility = 0.0;
    traceRayEXT(sceneTlas,
                gl_RayFlagsOpaqueEXT |
                    gl_RayFlagsTerminateOnFirstHitEXT |
                    gl_RayFlagsSkipClosestHitShaderEXT,
                0xFF,
                0,
                0,
                1,
                shadowOrigin,
                0.001,
                -lightDirection,
                100.0,
                1);

    const float ambient = 0.2;
    const float factor = ambient + (1.0 - ambient) * shadowVisibility;
    payload = baseColor * factor;
}
