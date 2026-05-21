#ifndef LG_PATHTRACE_RANDOM_GLSL
#define LG_PATHTRACE_RANDOM_GLSL

uint lgPcgHash(uint value)
{
    value = value * 747796405u + 2891336453u;
    const uint shift = (value >> 28u) + 4u;
    value = ((value >> shift) ^ value) * 277803737u;
    return (value >> 22u) ^ value;
}

float lgRandom01(inout uint state)
{
    state = lgPcgHash(state);
    return float(state) * (1.0 / 4294967296.0);
}

#endif
