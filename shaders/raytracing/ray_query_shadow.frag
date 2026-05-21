#version 460
#extension GL_EXT_ray_query : require

layout(set = 0, binding = 0) uniform accelerationStructureEXT sceneTlas;
layout(location = 0) in vec2 fragUv;
layout(location = 0) out vec4 outColor;

void main()
{
    const vec3 origin = vec3(0.0, 0.0, -3.0);
    const vec3 direction = normalize(vec3(fragUv * 2.0 - 1.0, 1.5));

    rayQueryEXT query;
    rayQueryInitializeEXT(query,
                          sceneTlas,
                          gl_RayFlagsOpaqueEXT |
                              gl_RayFlagsTerminateOnFirstHitEXT,
                          0xFF,
                          origin,
                          0.001,
                          direction,
                          100.0);
    while (rayQueryProceedEXT(query)) {
    }

    const bool hit = rayQueryGetIntersectionTypeEXT(query, true) !=
                     gl_RayQueryCommittedIntersectionNoneEXT;
    outColor = hit ? vec4(0.12, 0.10, 0.08, 1.0)
                   : vec4(0.03, 0.05, 0.09, 1.0);
}
