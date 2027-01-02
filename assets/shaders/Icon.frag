#version 450

layout(set = 0, binding = 2) uniform sampler2D image;
layout(std140, set = 1, binding = 1) uniform Filter
{
    vec4 parameters;
};
layout(location = 0) in vec2 uv;
layout(location = 1) in vec4 color;
layout(location = 0) out vec4 result;

void main()
{
    vec2 size = vec2(textureSize(image, 0));
    float strength = max(parameters.x, 0.0);
    vec2 dx = dFdx(uv) * strength;
    vec2 dy = dFdy(uv) * strength;
    float spacing = 0.5 * max(length(dx * size), length(dy * size));
    float level = log2(max(spacing, 1.0));
    vec2 a = (dx + dy) * 0.25;
    vec2 b = (dx - dy) * 0.25;
    vec4 mean = 0.25 * (textureLod(image, uv + a, level) + textureLod(image, uv - a, level)
                      + textureLod(image, uv + b, level) + textureLod(image, uv - b, level));
    mean.a = mix(mean.a, smoothstep(0.125, 0.875, mean.a), clamp(parameters.y, 0.0, 1.0));
    result = color * mean;
}
