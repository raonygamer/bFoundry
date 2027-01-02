#version 450
#extension GL_GOOGLE_include_directive : require

#include "foundry/graphics/Fog.glsl"

layout(set = 0, binding = 2) uniform sampler2D surface;
layout(std140, set = 1, binding = 1) uniform Atmosphere
{
    FoundryFog fog;
};
layout(location = 0) in vec3 uv;
layout(location = 1) in vec3 lighting;
layout(location = 0) out vec4 color;

void main()
{
    vec4 texel = textureProj(surface, uv);
    // USA 0x2AA300 blends the reflection toward white and supplies its own opacity.
    vec3 rgb = mix(texel.rgb, vec3(1.0), lighting.x);
    color = vec4(FoundryApplyFog(fog, rgb), lighting.y + lighting.z * texel.a);
}
