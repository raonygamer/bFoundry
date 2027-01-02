#version 450
#extension GL_GOOGLE_include_directive : require

#include "foundry/graphics/Fog.glsl"

#include "foundry/graphics/Reactive.glsl"

layout(set = 0, binding = 2) uniform sampler2D reflected;
layout(set = 0, binding = 3) uniform sampler2D caustics;
layout(std140, set = 1, binding = 1) uniform Water
{
    FoundryFog fog;
    vec2 inverseSize;
    uint animated;
};

layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 color;

void main()
{
    // USA 0x2A98F8 projects to the reflected camera with the opposite vertical axis.
    vec2 screen = gl_FragCoord.xy * inverseSize;
    vec3 base = texture(reflected, vec2(screen.x, 1.0 - screen.y)).rgb;
    base = FoundryApplyFog(fog, base);
    // USA 0x177B41 selects inverse source alpha for the second pass.
    if (animated != 0u)
    {
        vec4 layer = texture(caustics, uv);
        base = mix(layer.rgb, base, layer.a);
    }
    color = vec4(base, 1.0);
#ifdef FOUNDRY_VELOCITY
    FoundryReactive();
#endif
}
