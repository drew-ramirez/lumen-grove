#ifndef LG_PATHTRACE_SAMPLING_GLSL
#define LG_PATHTRACE_SAMPLING_GLSL

vec3 lgCosineWeightedHemisphere(vec2 u)
{
    const float phi = 6.28318530718 * u.x;
    const float radius = sqrt(clamp(u.y, 0.0, 1.0));
    const float z = sqrt(max(0.0, 1.0 - radius * radius));
    return vec3(cos(phi) * radius, sin(phi) * radius, z);
}

#endif
