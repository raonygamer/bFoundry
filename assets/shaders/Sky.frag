#version 450

layout(set = 0, binding = 2) uniform sampler2D gradient;
layout(set = 0, binding = 3) uniform sampler2D cloudMap;
layout(std140, set = 1, binding = 1) uniform Sky
{
    vec3 gradientTint;
    uint planar;
    vec3 tint;
    uint hasGradient;
};

layout(location = 0) in vec2 clouds;
layout(location = 1) in vec3 direction;
layout(location = 0) out vec4 color;

void main()
{
    vec2 uv = planar != 0u ? direction.zx * 0.5 + 0.5 : clouds;
    vec4 layer = texture(cloudMap, uv);
    vec3 base = vec3(0.0);
    if (hasGradient != 0u)
    {
        // Composite the two colour columns directly. The intermediate alpha-only bands
        // never contribute to RGB. The dome uses the cloud texture's alpha for coverage.
        float v = 0.765625 - 0.75 * direction.y;
        vec3 first = texture(gradient, vec2(0.015625, v)).rgb * gradientTint;
        vec3 second = texture(gradient, vec2(0.515625, v)).rgb * gradientTint;
        base = first * (second + 1.0 - first);
    }
    color = vec4(mix(base, layer.rgb, layer.a) * tint * (128.0 / 255.0), 0.0);
}
