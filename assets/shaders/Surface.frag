#version 450
#extension GL_GOOGLE_include_directive : require

#include "foundry/graphics/Fog.glsl"

#include "foundry/graphics/VelocityOutput.glsl"

layout(set = 0, binding = 2) uniform sampler2D base;
layout(std140, set = 1, binding = 1) uniform Lighting
{
    FoundryFog fog;
    vec4 tint;
    vec4 linear;
    vec4 square;
    vec4 crossTerms;
};

layout(location = 0) in vec2 uv;
layout(location = 1) in vec3 normal;
layout(location = 0) out vec4 color;

void main()
{
    vec4 texel = texture(base, uv);
    if (texel.a <= tint.w)
        discard;

    // Evaluate the degree-two irradiance in world space after normal interpolation.
    vec3 n = normalize(normal);
    float light = dot(linear, vec4(n, 1.0)) + dot(square.xyz, n * n) + dot(crossTerms.xyz, n * n.yzx);
    color = vec4(texel.rgb * tint.rgb * clamp(light, 0.0, 1.0), texel.a);
    color.rgb = FoundryApplyFog(fog, color.rgb);
#ifdef FOUNDRY_VELOCITY
    FoundryWriteVelocity(1.0 - clamp(color.a, 0.0, 1.0));
#endif
}
