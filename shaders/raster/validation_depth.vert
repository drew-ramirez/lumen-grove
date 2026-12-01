#version 450

layout(push_constant) uniform DepthDraw {
    mat4 projection;
    vec4 colorDistance;
    vec4 placement;
} draw;

layout(location = 0) out vec3 outColor;

void main()
{
    const vec2 vertices[3] = vec2[](vec2(-0.28, -0.22),
                                    vec2(0.28, -0.22),
                                    vec2(0.0, 0.32));
    int vertex = gl_VertexIndex;
    if (draw.placement.z != 0.0 && vertex != 0) {
        vertex = 3 - vertex;
    }
    float distance = draw.colorDistance.w;
    vec2 position = (vertices[vertex] + draw.placement.xy) * distance;
    gl_Position = draw.projection * vec4(position, -distance, 1.0);
    outColor = draw.colorDistance.rgb;
}
