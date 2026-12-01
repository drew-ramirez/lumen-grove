#version 450

#include "common/bindings.glsl"
#include "common/lights.glsl"
#include "common/pbr.glsl"

layout(location = 0) in vec3 inColor;
layout(location = 1) in vec2 inUv;
layout(location = 2) in vec3 inNormal;
layout(location = 3) in vec3 inWorldPosition;
layout(location = 4) in vec4 inTangent;
layout(location = 5) in vec4 inShadowPosition;

layout(set = LG_SET_GLOBAL, binding = LG_BINDING_LIGHTING) uniform LightingBlock {
    LightingGpuData lighting;
} lightingData;

layout(set = LG_SET_GLOBAL, binding = LG_BINDING_CAMERA) uniform CameraBlock {
    mat4 view;
    mat4 projection;
    mat4 viewProjection;
    vec4 cameraPosition;
} cameraData;

layout(set = LG_SET_GLOBAL, binding = LG_BINDING_SHADOW_DATA) uniform ShadowBlock {
    mat4 lightViewProjection;
    vec4 parameters;
} shadowData;

layout(set = LG_SET_MATERIAL, binding = LG_BINDING_MATERIAL_DATA) uniform MaterialBlock {
    vec4 baseColor;
    vec4 pbrFactors;
    vec4 emissive;
    vec4 iblParameters;
    vec4 materialControls;
} materialData;

layout(set = LG_SET_MATERIAL, binding = LG_BINDING_BASE_COLOR_TEXTURE) uniform sampler2D baseColorTexture;
layout(set = LG_SET_MATERIAL, binding = LG_BINDING_NORMAL_TEXTURE) uniform sampler2D normalTexture;
layout(set = LG_SET_MATERIAL, binding = LG_BINDING_IRRADIANCE_MAP) uniform samplerCube irradianceMap;
layout(set = LG_SET_MATERIAL, binding = LG_BINDING_PREFILTERED_ENVIRONMENT) uniform samplerCube prefilteredEnvironment;
layout(set = LG_SET_MATERIAL, binding = LG_BINDING_BRDF_LUT) uniform sampler2D brdfLut;
layout(set = LG_SET_MATERIAL, binding = LG_BINDING_METALLIC_ROUGHNESS_TEXTURE) uniform sampler2D metallicRoughnessTexture;
layout(set = LG_SET_MATERIAL, binding = LG_BINDING_OCCLUSION_TEXTURE) uniform sampler2D occlusionTexture;
layout(set = LG_SET_MATERIAL, binding = LG_BINDING_EMISSIVE_TEXTURE) uniform sampler2D emissiveTexture;
layout(set = LG_SET_GLOBAL, binding = LG_BINDING_SHADOW_MAP) uniform sampler2D shadowMap;

layout(location = 0) out vec4 outColor;

void buildTangentBasis(out vec3 normal, out vec3 tangent, out vec3 bitangent)
{
    normal = normalize(inNormal);
    tangent = inTangent.xyz - normal * dot(normal, inTangent.xyz);
    if (length(tangent) < 0.0001) {
        vec3 axis = abs(normal.y) < 0.999 ? vec3(0.0, 1.0, 0.0)
                                          : vec3(1.0, 0.0, 0.0);
        tangent = cross(axis, normal);
    }
    tangent = normalize(tangent);
    bitangent = normalize(cross(normal, tangent) * inTangent.w);
}

float sampleShadowVisibility(vec3 geometryNormal, vec3 toLight)
{
    if (shadowData.parameters.x < 0.5) {
        return 1.0;
    }

    float cosine = clamp(dot(geometryNormal, toLight), 0.0, 1.0);
    float sine = sqrt(max(1.0 - cosine * cosine, 0.0));
    float slope = min(sine / max(cosine, 0.1), 2.0);
    vec3 offset = geometryNormal * (shadowData.parameters.z * sine);
    vec4 shadowPosition = inShadowPosition +
                          shadowData.lightViewProjection * vec4(offset, 0.0);
    vec3 projected = shadowPosition.xyz / shadowPosition.w;
    if (projected.x < -1.0 || projected.x > 1.0 || projected.y < -1.0 ||
        projected.y > 1.0 || projected.z < 0.0 || projected.z > 1.0) {
        return 1.0;
    }

    vec2 uv = vec2(projected.x, -projected.y) * 0.5 + 0.5;
    vec2 texel = 1.0 / vec2(textureSize(shadowMap, 0));
    float receiverDepth = projected.z +
                          shadowData.parameters.y *
                          (1.0 + shadowData.parameters.w * slope);
    float visibility = 0.0;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            float occluderDepth = textureLod(
                shadowMap, uv + vec2(x, y) * texel, 0.0).r;
            float weight = float((2 - abs(x)) * (2 - abs(y)));
            visibility += receiverDepth >= occluderDepth ? weight : 0.0;
        }
    }
    return visibility / 16.0;
}

vec3 evaluateDirectLighting(vec3 baseColor,
                            float metallic,
                            float roughness,
                            vec3 normal,
                            vec3 geometryNormal,
                            vec3 viewDirection)
{
    vec3 result = vec3(0.0);

    uint directionalCount = min(lightingData.lighting.counts.x, lgMaxDirectionalLights);
    for (uint index = 0U; index < directionalCount; ++index) {
        DirectionalLightGpu light = lightingData.lighting.directionalLights[index];
        vec3 toLight = normalize(-light.directionIntensity.xyz);
        vec3 radiance = light.color.rgb * light.directionIntensity.w;
        if (index == 0U) {
            radiance *= sampleShadowVisibility(geometryNormal, toLight);
        }
        result += evaluateDirectPbr(baseColor,
                                    metallic,
                                    roughness,
                                    normal,
                                    viewDirection,
                                    toLight,
                                    radiance);
    }

    uint pointCount = min(lightingData.lighting.counts.y, lgMaxPointLights);
    for (uint index = 0U; index < pointCount; ++index) {
        PointLightGpu light = lightingData.lighting.pointLights[index];
        vec3 offset = light.positionRadius.xyz - inWorldPosition;
        float distanceToLight = length(offset);
        vec3 toLight = distanceToLight > 0.0001 ? offset / distanceToLight
                                                : vec3(0.0, 1.0, 0.0);
        float radius = max(light.positionRadius.w, 0.0001);
        float attenuation = clamp(1.0 - distanceToLight / radius, 0.0, 1.0);
        attenuation *= attenuation;
        vec3 radiance = light.colorIntensity.rgb * light.colorIntensity.w *
                        attenuation;
        result += evaluateDirectPbr(baseColor,
                                    metallic,
                                    roughness,
                                    normal,
                                    viewDirection,
                                    toLight,
                                    radiance);
    }

    return result;
}

vec3 evaluateIbl(vec3 baseColor,
                 float metallic,
                 float roughness,
                 float ao,
                 vec3 normal,
                 vec3 viewDirection)
{
    vec2 environment = lightingData.lighting.iblParameters.xy;
    if (environment.x < 0.5 || environment.y <= 0.0) {
        return vec3(0.03) * baseColor * ao;
    }

    vec3 f0 = mix(vec3(0.04), baseColor, metallic);
    float ndotv = max(dot(normal, viewDirection), 0.0);
    vec3 irradiance = texture(irradianceMap, normal).rgb;
    vec3 reflection = reflect(-viewDirection, normal);
    float maxMip = float(textureQueryLevels(prefilteredEnvironment) - 1);
    vec3 prefiltered =
        textureLod(prefilteredEnvironment, reflection, roughness * maxMip).rgb;
    vec2 brdf = texture(brdfLut, vec2(ndotv, roughness)).rg;
    vec3 singleScatter = f0 * brdf.x + brdf.y;
    float missingEnergy = 1.0 - min(brdf.x + brdf.y, 1.0);
    vec3 averageFresnel = f0 + (1.0 - f0) / 21.0;
    vec3 multipleScatter = missingEnergy * singleScatter * averageFresnel /
                           max(1.0 - missingEnergy * averageFresnel, 0.0001);
    vec3 diffuseWeight = max(1.0 - singleScatter - multipleScatter, 0.0) *
                         (1.0 - metallic);
    return (prefiltered * singleScatter +
            irradiance * (baseColor * diffuseWeight + multipleScatter)) *
           ao * environment.y;
}

void main()
{
    vec3 geometryNormal;
    vec3 tangent;
    vec3 bitangent;
    buildTangentBasis(geometryNormal, tangent, bitangent);

    vec4 texel = texture(baseColorTexture, inUv) * materialData.baseColor;
    if (uint(materialData.materialControls.x + 0.5) == 1U &&
        texel.a < materialData.materialControls.y) {
        discard;
    }

    vec3 tangentNormal = texture(normalTexture, inUv).xyz * 2.0 - 1.0;
    tangentNormal.xy *= materialData.materialControls.z;
    vec3 normal = normalize(mat3(tangent, bitangent, geometryNormal) *
                            normalize(tangentNormal));

    vec3 baseColor = max(texel.rgb * inColor, vec3(0.0));
    vec4 metallicRoughness = texture(metallicRoughnessTexture, inUv);
    float metallic = clamp(materialData.pbrFactors.x * metallicRoughness.b,
                           0.0,
                           1.0);
    float roughness = clamp(materialData.pbrFactors.y * metallicRoughness.g,
                            0.04,
                            1.0);
    float ao = clamp(materialData.pbrFactors.z * texture(occlusionTexture, inUv).r,
                     0.0,
                     1.0);
    vec3 emissive = materialData.emissive.rgb * texture(emissiveTexture, inUv).rgb;
    uint debugMode = lightingData.lighting.materialDebugMode;
    if (debugMode == 0U) {
        debugMode = uint(materialData.pbrFactors.w + 0.5);
    }

    if (debugMode == 1U) {
        outColor = vec4(normal * 0.5 + 0.5, 1.0);
        return;
    }
    if (debugMode == 2U) {
        outColor = vec4(tangent * 0.5 + 0.5, 1.0);
        return;
    }
    if (debugMode == 3U) {
        outColor = vec4(bitangent * 0.5 + 0.5, 1.0);
        return;
    }
    if (debugMode == 4U) {
        outColor = vec4(baseColor, texel.a);
        return;
    }
    if (debugMode == 5U) {
        outColor = vec4(vec3(metallic), 1.0);
        return;
    }
    if (debugMode == 6U) {
        outColor = vec4(vec3(roughness), 1.0);
        return;
    }
    if (debugMode == 7U) {
        outColor = vec4(vec3(ao), 1.0);
        return;
    }
    if (debugMode == 8U) {
        outColor = vec4(emissive, 1.0);
        return;
    }
    if (debugMode == 9U) {
        outColor = vec4(vec3(texel.a), 1.0);
        return;
    }
    if (debugMode == 10U) {
        outColor = inTangent.w < 0.0 ? vec4(1.0, 0.15, 0.1, 1.0)
                                     : vec4(0.1, 0.8, 0.25, 1.0);
        return;
    }
    if (debugMode == 11U) {
        outColor = vec4(fract(inUv), 0.0, 1.0);
        return;
    }

    vec3 viewDirection =
        normalize(cameraData.cameraPosition.xyz - inWorldPosition);
    vec3 direct = evaluateDirectLighting(
        baseColor, metallic, roughness, normal, geometryNormal, viewDirection);
    vec3 ibl = evaluateIbl(baseColor, metallic, roughness, ao, normal, viewDirection);
    vec3 color = direct + ibl + emissive;
    outColor = vec4(color, texel.a);
}
