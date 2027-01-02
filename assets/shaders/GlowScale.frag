#version 450

layout(set = 0, binding = 2) uniform sampler2D image;
layout(std140, set = 1, binding = 1) uniform Scale
{
    vec2 inverseSize;
    float opacity;
};

layout(location = 0) out vec4 color;

void main()
{
    color = vec4(texture(image, gl_FragCoord.xy * inverseSize).rgb, opacity);
}
