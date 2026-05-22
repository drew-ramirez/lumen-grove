#version 460
#extension GL_EXT_ray_tracing : require

layout(location = 1) rayPayloadInEXT vec3 reflectedPayload;

void main()
{
    const float t = clamp(gl_WorldRayDirectionEXT.y * 0.5 + 0.5, 0.0, 1.0);
    reflectedPayload = vec3(0.02, 0.04, 0.08) + t * vec3(0.18, 0.22, 0.32);
}
