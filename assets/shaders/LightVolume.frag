#version 450

layout(std140, set = 1, binding = 1) uniform Material
{
    layout(offset = 48) float cutoff;
};

layout(location = 0) in vec4 diffuse;
layout(location = 0) out vec4 color;

void main()
{
    // USA 0x171134 resets fog for this target. Only material alpha rejection remains.
    if (diffuse.a <= cutoff)
        discard;
    color = diffuse;
}
