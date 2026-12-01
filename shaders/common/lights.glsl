#ifndef LG_COMMON_LIGHTS_GLSL
#define LG_COMMON_LIGHTS_GLSL

const uint lgMaxDirectionalLights = 2U;
const uint lgMaxPointLights = 8U;

struct DirectionalLightGpu {
    vec4 directionIntensity;
    vec4 color;
};

struct PointLightGpu {
    vec4 positionRadius;
    vec4 colorIntensity;
};

struct LightingGpuData {
    DirectionalLightGpu directionalLights[lgMaxDirectionalLights];
    PointLightGpu pointLights[lgMaxPointLights];
    uvec4 counts;
    vec2 iblParameters;
    uint materialDebugMode;
    uint _padding;
};

vec3 evaluateUploadedLighting(LightingGpuData lighting,
                              vec3 normal,
                              vec3 worldPosition,
                              vec3 viewDirection,
                              float specularStrength,
                              float shininess)
{
    vec3 n = normalize(normal);
    vec3 v = normalize(viewDirection);
    vec3 result = vec3(0.22);

    uint directionalCount = min(lighting.counts.x, lgMaxDirectionalLights);
    for (uint index = 0U; index < directionalCount; ++index) {
        DirectionalLightGpu light = lighting.directionalLights[index];
        vec3 toLight = normalize(-light.directionIntensity.xyz);
        // Lambert diffuse: matte light from how much the normal faces the light.
        float diffuse = max(dot(n, toLight), 0.0);
        // Blinn-Phong specular: shiny highlight from the light/view half vector.
        vec3 halfVector = normalize(toLight + v);
        float specular = pow(max(dot(n, halfVector), 0.0), shininess) *
                         specularStrength;
        result += light.color.rgb * light.directionIntensity.w *
                  (diffuse + specular);
    }

    uint pointCount = min(lighting.counts.y, lgMaxPointLights);
    for (uint index = 0U; index < pointCount; ++index) {
        PointLightGpu light = lighting.pointLights[index];
        vec3 offset = light.positionRadius.xyz - worldPosition;
        float distanceToLight = length(offset);
        vec3 toLight = distanceToLight > 0.0001 ? offset / distanceToLight
                                                : vec3(0.0, 1.0, 0.0);
        float radius = max(light.positionRadius.w, 0.0001);
        float attenuation = clamp(1.0 - distanceToLight / radius, 0.0, 1.0);
        attenuation *= attenuation;
        // Lambert diffuse: matte light from how much the normal faces the light
        float diffuse = max(dot(n, toLight), 0.0);
        // Blinn-Phong specular: shiny highlight from the light/view half vector
        vec3 halfVector = normalize(toLight + v);
        float specular = pow(max(dot(n, halfVector), 0.0), shininess) *
                         specularStrength;
        result += light.colorIntensity.rgb * light.colorIntensity.w *
                  (diffuse + specular) * attenuation;
    }

    return result;
}

#endif
