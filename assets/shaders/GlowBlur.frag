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

// Each of the three adjacent taps averages a box one tap wide. The other
// pass also averages across this axis. Their convolution is a trapezoid
// with a flat centre and linear shoulders, separable into the same two passes.
vec3 emission(vec2 uv, vec2 pixel)
{
    float scale = max(axis.x, axis.y);
    if (scale <= 1.0)
    {
        vec2 offset = axis * pixel * (7.0 / 6.0);
        return (texture(image, uv - offset).rgb + texture(image, uv).rgb + texture(image, uv + offset).rgb) / 3.0;
    }

    vec2 stepUV = pixel * (axis / scale);
    float pitch = scale * (7.0 / 6.0);
    vec3 sum = texture(image, uv).rgb;
    float total = 1.0;
    // One bilinear lookup per pair of adjacent texels on each side.
    for (float i = 1.0; i < 2.0 * pitch; i += 2.0)
    {
        vec2 pair = clamp(2.0 - vec2(i, i + 1.0) / pitch, 0.0, 1.0);
        float weight = pair.x + pair.y;
        vec2 offset = stepUV * (i + pair.y / weight);
        sum += weight * (texture(image, uv - offset).rgb + texture(image, uv + offset).rgb);
        total += 2.0 * weight;
    }
    return sum / total;
}

void main()
{
    vec2 pixel = 1.0 / vec2(textureSize(image, 0));
    vec2 uv = gl_FragCoord.xy * pixel;
    vec3 blurred = emission(uv, pixel);
    if (addHalo != 0.0)
        blurred += texture(halo, uv).rgb;
    color = vec4(min(blurred, vec3(1.0)), opacity);
}
