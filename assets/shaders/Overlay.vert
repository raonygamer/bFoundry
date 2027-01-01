#version 450

layout(std140, set = 1, binding = 0) uniform Canvas
{
    vec4 mapping;
};
layout(location = 0) in vec2 position;
layout(location = 1) in vec2 coordinates;
layout(location = 2) in vec4 tint;
layout(location = 3) in float depth;
layout(location = 0) out vec2 uv;
layout(location = 1) out vec4 color;

void main()
{
    gl_Position = vec4(position * mapping.xy + mapping.zw, depth, 1.0);
    uv = coordinates;
    color = tint;
}
