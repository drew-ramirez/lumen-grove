#ifndef LG_COMMON_PBR_GLSL
#define LG_COMMON_PBR_GLSL

const float lgPi = 3.14159265359;

float distributionGgx(vec3 normal, vec3 halfVector, float roughness)
{
    float alpha = roughness * roughness;
    float alpha2 = alpha * alpha;
    float ndoth = max(dot(normal, halfVector), 0.0);
    float denominator = ndoth * ndoth * (alpha2 - 1.0) + 1.0;
    return alpha2 / max(lgPi * denominator * denominator, 0.0001);
}

float geometrySchlickGgx(float ndotv, float roughness)
{
    float r = roughness + 1.0;
    float k = (r * r) / 8.0;
    return ndotv / max(ndotv * (1.0 - k) + k, 0.0001);
}

float geometrySmith(vec3 normal, vec3 viewDirection, vec3 lightDirection, float roughness)
{
    float ndotv = max(dot(normal, viewDirection), 0.0);
    float ndotl = max(dot(normal, lightDirection), 0.0);
    return geometrySchlickGgx(ndotv, roughness) *
           geometrySchlickGgx(ndotl, roughness);
}

vec3 fresnelSchlick(float cosTheta, vec3 f0)
{
    return f0 + (1.0 - f0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

vec3 fresnelSchlickRoughness(float cosTheta, vec3 f0, float roughness)
{
    return f0 + (max(vec3(1.0 - roughness), f0) - f0) *
                    pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

vec3 evaluateDirectPbr(vec3 baseColor,
                       float metallic,
                       float roughness,
                       vec3 normal,
                       vec3 viewDirection,
                       vec3 lightDirection,
                       vec3 radiance)
{
    vec3 halfVector = normalize(viewDirection + lightDirection);
    vec3 f0 = mix(vec3(0.04), baseColor, metallic);
    vec3 fresnel = fresnelSchlick(max(dot(halfVector, viewDirection), 0.0), f0);
    float distribution = distributionGgx(normal, halfVector, roughness);
    float geometry = geometrySmith(normal, viewDirection, lightDirection, roughness);
    float ndotv = max(dot(normal, viewDirection), 0.0);
    float ndotl = max(dot(normal, lightDirection), 0.0);

    vec3 specular = (distribution * geometry * fresnel) /
                    max(4.0 * ndotv * ndotl, 0.0001);
    vec3 kd = (vec3(1.0) - fresnel) * (1.0 - metallic);
    return (kd * baseColor / lgPi + specular) * radiance * ndotl;
}

#endif
