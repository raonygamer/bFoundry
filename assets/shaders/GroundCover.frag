#version 450

layout(set = 0, binding = 2) uniform sampler2D base;
layout(location = 0) in vec2 uv;
layout(location = 1) in vec4 diffuse;
layout(location = 0) out vec4 color;

void main()
{
    color = texture(base, uv) * diffuse;
    if (color.a < 32.0 / 255.0)
        discard;
}
