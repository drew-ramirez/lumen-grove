#ifndef LG_CSM_SAMPLING_GLSL
#define LG_CSM_SAMPLING_GLSL

uint lgSelectCascade(float viewDepth, vec4 cascadeSplits)
{
    if (viewDepth <= cascadeSplits.x) {
        return 0U;
    }
    if (viewDepth <= cascadeSplits.y) {
        return 1U;
    }
    if (viewDepth <= cascadeSplits.z) {
        return 2U;
    }
    return 3U;
}

#endif
