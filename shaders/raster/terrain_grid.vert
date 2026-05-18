#version 450

layout(location = 0) out vec2 outUv;
layout(location = 1) out vec3 outNormal;

layout(set = 0, binding = 0) uniform sampler2D heightMap;

layout(push_constant) uniform TerrainRenderPushConstants {
    uint gridResolution;
    float worldSizeX;
    float worldSizeY;
    float heightScale;
    uint mode;
    uint pad0;
    uint pad1;
    uint pad2;
} renderParams;

void main()
{
    const uint resolution = max(renderParams.gridResolution, 2U);
    const uint vertex = uint(gl_VertexIndex);
    const uint x = vertex % resolution;
    const uint y = vertex / resolution;
    const vec2 uv = vec2(x, y) / vec2(resolution - 1U);
    const float height = texture(heightMap, uv).r;
    const vec2 position = (uv - vec2(0.5)) *
                          vec2(renderParams.worldSizeX, renderParams.worldSizeY);

    outUv = uv;
    outNormal = vec3(0.0, 1.0, 0.0);
    gl_Position = vec4(position.x * 0.08,
                       height * renderParams.heightScale * 0.08,
                       position.y * 0.08,
                       1.0);
}
