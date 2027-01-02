#version 450

layout(std140, set = 1, binding = 0) uniform Flash
{
    mat4 clip;
    vec4 center;
    vec4 right;
    vec4 up;
    vec4 color;
};

layout(location = 0) out vec2 uv;
layout(location = 1) flat out vec4 tint;

void main()
{
    uv = vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1);
    vec2 offset = uv * 2.0 - 1.0;
    gl_Position = clip * (center + offset.x * right + offset.y * up);
    tint = color;
}
