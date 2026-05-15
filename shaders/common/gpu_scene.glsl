#ifndef LG_GPU_SCENE_GLSL
#define LG_GPU_SCENE_GLSL

struct GpuInstance {
    mat4 worldFromLocal;
    mat4 previousWorldFromLocal;
    vec4 boundsSphere;
    uint meshIndex;
    uint materialIndex;
    uint objectId;
    uint flags;
};

struct GpuMaterial {
    vec4 baseColorFactor;
    vec4 pbrFactors;
    vec4 emissiveFactor;
    uint baseColorTexture;
    uint metallicRoughnessTexture;
    uint normalTexture;
    uint occlusionTexture;
};

#endif
