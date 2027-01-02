#version 450
#extension GL_GOOGLE_include_directive : require

#include "foundry/graphics/Fog.glsl"

#include "foundry/graphics/VelocityOutput.glsl"

layout(set = 0, binding = 2) uniform sampler2D base;
layout(std140, set = 1, binding = 1) uniform Surface
{
    FoundryFog fog;
    float cutoff;
};
layout(location = 0) in vec2 uv;
layout(location = 1) in vec3 diffuse;
layout(location = 0) out vec4 color;

void main()
{
    vec4 texel = texture(base, uv);
    if (texel.a <= cutoff)
        discard;
    color = vec4(texel.rgb * diffuse, texel.a);
    color.rgb = FoundryApplyFog(fog, color.rgb);
#ifdef FOUNDRY_VELOCITY
    FoundryWriteVelocity(1.0 - clamp(color.a, 0.0, 1.0));
#endif
}
