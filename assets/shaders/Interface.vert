#version 450

layout(std140, set = 1, binding = 0) uniform Canvas
{
    vec2 scale;
    float depth;
    float textured;
    vec2 uvScale;
};
layout(location = 0) in vec2 position;
layout(location = 1) in vec2 coordinates;
layout(location = 2) in vec4 tint;
layout(location = 0) out vec2 uv;
layout(location = 1) out vec4 color;
layout(location = 2) flat out float sampleImage;

void main()
{
    gl_Position = vec4(position * scale - 1.0, depth, 1.0);
    uv = coordinates * uvScale;
    color = tint.bgra;
    sampleImage = textured;
}
