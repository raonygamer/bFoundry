#version 450
#extension GL_GOOGLE_include_directive : require

#include "foundry/graphics/Reactive.glsl"

layout(set = 0, binding = 2) uniform sampler2D sprite;
layout(location = 0) in vec2 uv;
layout(location = 1) flat in vec3 tint;
layout(location = 0) out vec4 color;

void main()
{
    color = texture(sprite, uv) * vec4(tint, 1.0);
#ifdef FOUNDRY_VELOCITY
    FoundryReactive();
#endif
}
