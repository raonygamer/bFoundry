#version 450
#extension GL_GOOGLE_include_directive : require

#include "foundry/graphics/Fog.glsl"

#include "foundry/graphics/Reactive.glsl"

layout(set = 0, binding = 2) uniform sampler2D base;
layout(std140, set = 1, binding = 1) uniform Atmosphere
{
    FoundryFog fog;
};
layout(location = 0) in vec2 uv;
layout(location = 1) in vec4 diffuse;
layout(location = 0) out vec4 color;

void main()
{
    color = texture(base, uv) * diffuse;
    if (color.a < 32.0 / 255.0)
        discard;
    color.rgb = FoundryApplyFog(fog, color.rgb);
#ifdef FOUNDRY_VELOCITY
    FoundryReactive();
#endif
}
