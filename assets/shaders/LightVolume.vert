#version 450
#extension GL_GOOGLE_include_directive : require

#include "foundry/graphics/Scene.glsl"
#include "foundry/display/Normal.glsl"

layout(std140, set = 1, binding = 1) uniform Material
{
    vec4 face;
    vec4 edge;
    vec3 eye;
    float range;
};

layout(location = 0) in vec3 position;
layout(location = 1) in uint packedNormal;
layout(location = 2) in vec4 tint;
layout(location = 0) out vec4 diffuse;

void main()
{
    gl_Position = foundryView.Clip * FoundryPosition(FoundryObject().Current, position);

    // USA 0x2A8500 weights the two colours before interpolation across each strip.
    vec3 delta = position - eye;
    float inverseDistance = inversesqrt(max(dot(delta, delta), 1e-12));
    float facing = dot(delta * inverseDistance, SurfaceNormal(packedNormal));
    float square = facing * facing;
    diffuse = mix(edge, face, square * square) * tint;
    diffuse.a *= min(1.0, range * inverseDistance);
    diffuse = clamp(diffuse, 0.0, 1.0);
}
