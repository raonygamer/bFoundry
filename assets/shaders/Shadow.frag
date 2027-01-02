#version 450

layout(set = 0, binding = 2) uniform sampler2D mask;
layout(location = 0) in vec2 uv;
layout(location = 1) flat in float opacity;
layout(location = 0) out vec4 color;

void main()
{
    vec2 dx = dFdx(uv);
    vec2 dy = dFdy(uv);
    if (any(greaterThan(abs(uv - 0.5), vec2(0.5))))
        discard;
    vec4 sampleColor = textureGrad(mask, uv, dx, dy);
    color = vec4(sampleColor.rgb, sampleColor.a * opacity);
}
