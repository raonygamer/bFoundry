#version 450
#extension GL_GOOGLE_include_directive : require

#include "foundry/graphics/Scene.glsl"
#include "foundry/display/Normal.glsl"

#include "foundry/graphics/Velocity.glsl"

layout(location = 0) in vec3 position;
layout(location = 1) in uint packedNormal;
layout(location = 2) in vec2 baseUV;
layout(location = 0) out vec2 uv;
layout(location = 1) out vec3 normal;

void main()
{
    uint world = FoundryObject().Current;
    gl_Position = foundryView.Clip * FoundryPosition(world, position);
    uv = baseUV;
    normal = FoundryTransform(world, vec4(SurfaceNormal(packedNormal), 0.0));
#ifdef FOUNDRY_VELOCITY
    FoundryVelocity(position);
#endif
}
