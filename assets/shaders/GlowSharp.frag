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
    // Reconstruct the three quarter-grid taps at every scene pixel. Pair
    // adjacent texels on each side using the sampler's linear interpolation.
    const float weights[6] = float[6](35, 43, 36, 20, 7, 3);
    const float offsets[6] = float[6](23./35., 2.+21./43., 4.+16./36., 6.+8./20., 8.+3./7., 10.+1./3.);
    vec3 blurred = vec3(0);
    for (int i = 0; i < 6; ++i)
    {
        vec2 offset = axis * pixel * offsets[i];
        blurred += weights[i] * (texture(image, uv - offset).rgb + texture(image, uv + offset).rgb);
    }
    blurred /= 288.0;
    if (addHalo != 0.0)
        blurred += texture(halo, uv).rgb;
    color = vec4(min(blurred, vec3(1.0)), opacity);
}
