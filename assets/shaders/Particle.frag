#version 450
#extension GL_GOOGLE_include_directive : require

#include "foundry/graphics/Reactive.glsl"

layout(set = 0, binding = 2) uniform sampler2D sprite;
layout(location = 0) in vec2 uv;
layout(location = 1) in vec4 tint;
layout(location = 0) out vec4 color;

void main()
{
    color = texture(sprite, uv) * tint;
    if (color.a < 0.5 / 255.0)
        discard;
#ifdef FOUNDRY_VELOCITY
    FoundryReactive();
#endif
}
