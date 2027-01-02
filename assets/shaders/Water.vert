#version 450

layout(std140, set = 1, binding = 0) uniform Camera
{
    mat4 clip;
};

layout(location = 0) in vec3 position;
layout(location = 2) in vec2 mapping;
layout(location = 0) out vec2 uv;

void main()
{
    gl_Position = clip * vec4(position, 1.0);
    uv = mapping;
}
