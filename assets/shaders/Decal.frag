#version 450
#extension GL_GOOGLE_include_directive : require

#include "foundry/graphics/Fog.glsl"

layout(set = 0, binding = 2) uniform sampler2D atlas;
layout(std140, set = 1, binding = 1) uniform Atmosphere
{
    FoundryFog fog;
};
layout(location = 0) in vec2 uv;
layout(location = 1) flat in vec4 tint;
layout(location = 0) out vec4 color;

void main()
{
    color = texture(atlas, uv) * tint;
    color.rgb = FoundryApplyFog(fog, color.rgb);
}
