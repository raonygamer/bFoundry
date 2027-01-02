#version 450
#extension GL_GOOGLE_include_directive : require

#include "foundry/graphics/Scene.glsl"

#include "foundry/graphics/Velocity.glsl"

layout(std140, set = 1, binding = 1) uniform Mapping
{
    // The first 32 bytes hold the atmosphere read by World.frag.
    layout(offset = 32) float scroll;
};

layout(location = 0) in vec3 position;
layout(location = 1) in vec2 baseUV;
layout(location = 2) in vec2 lightUV;
layout(location = 0) out vec4 uv;

void main()
{
    gl_Position = foundryView.Clip * FoundryPosition(FoundryObject().Current, position);
    uv = vec4(baseUV + scroll, lightUV);
#ifdef FOUNDRY_VELOCITY
    FoundryVelocity(position);
#endif
}
