#version 450

layout(set = 0, binding = 2) uniform sampler2D image;
layout(set = 0, binding = 3) uniform sampler2D halo;
layout(std140, set = 1, binding = 1) uniform Kernel
{
    vec2 axis;
    float opacity;
    float addHalo;
};

layout(location = 0) out vec4 color;

void main()
{
    vec2 pixel = 1.0 / vec2(textureSize(image, 0));
    vec2 uv = gl_FragCoord.xy * pixel;
    vec2 offset = axis * pixel * (7.0 / 6.0);
    vec3 blurred = (texture(image, uv - offset).rgb + texture(image, uv).rgb + texture(image, uv + offset).rgb) / 3.0;
    if (addHalo != 0.0)
        blurred += texture(halo, uv).rgb;
    color = vec4(min(blurred, vec3(1.0)), opacity);
}
