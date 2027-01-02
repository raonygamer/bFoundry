#version 450
#extension GL_GOOGLE_include_directive : require

#include "foundry/graphics/Scene.glsl"
#include "foundry/display/Normal.glsl"
#include "foundry/display/Reflection.glsl"

#include "foundry/graphics/Velocity.glsl"

layout(location = 0) in vec3 position;
layout(location = 1) in uint packedNormal;
layout(location = 2) in vec2 baseUV;
layout(location = 0) out vec4 uv;
layout(location = 1) out vec3 diffuse;

void main()
{
    uint world = FoundryObject().Current;
    vec3 normal = SurfaceNormal(packedNormal);
    gl_Position = foundryView.Clip * FoundryPosition(world, position);
    diffuse = ReflectionLight(FoundryTransform(world, vec4(normal, 0.0)));
    uv = vec4(baseUV, ReflectionUV(position, normal));
#ifdef FOUNDRY_VELOCITY
    FoundryVelocity(position);
#endif
}
