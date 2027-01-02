#version 450
#extension GL_GOOGLE_include_directive : require

#include "foundry/graphics/Scene.glsl"

#include "foundry/graphics/Velocity.glsl"

layout(std140, set = 1, binding = 1) uniform Camera
{
    layout(offset = 32) vec3 eye;
};

layout(location = 0) in vec3 position;
layout(location = 1) in vec2 baseUV;
layout(location = 2) in vec2 lightUV;
layout(location = 0) out vec4 uv;
layout(location = 1) out vec3 gloss;

void main()
{
    uint world = FoundryObject().Current;
    vec4 point = FoundryPosition(world, position);
    gl_Position = foundryView.Clip * point;
    uv = vec4(baseUV, lightUV);

    // USA 0x1713DA transforms the eye into the rigid object's local frame.
    uint row = 3u * world;
    mat3 inverseRotation = mat3(foundryTransforms.Rows[row].xyz,
                                foundryTransforms.Rows[row + 1u].xyz,
                                foundryTransforms.Rows[row + 2u].xyz);
    vec3 delta = inverseRotation * (point.xyz - eye);
    float invDistance = inversesqrt(max(dot(delta, delta), 1e-20));
    vec3 ray = delta * invDistance;
    // USA 0x2A8398 projects the view direction before interpolation.
    gloss.xy = 0.5 + 0.25 * ray.xz / max(1.0 - ray.y, 1e-7);
    gloss.z = min(5.0 * invDistance, 1.0);
#ifdef FOUNDRY_VELOCITY
    FoundryVelocity(position);
#endif
}
