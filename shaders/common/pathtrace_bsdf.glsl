#ifndef LG_PATHTRACE_BSDF_GLSL
#define LG_PATHTRACE_BSDF_GLSL

vec3 lgDiffuseDirect(vec3 albedo, float normalDotLight)
{
    return albedo * max(normalDotLight, 0.0);
}

#endif
