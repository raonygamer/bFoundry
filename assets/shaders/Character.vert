#version 450
#extension GL_GOOGLE_include_directive : require

#include "foundry/display/Skinning.glsl"

#include "foundry/graphics/Velocity.glsl"

layout(location = 0) out vec2 uv;
layout(location = 1) out vec3 diffuse;

// Color.frag reads the fog and cutout prefix. Skinning can shorten a weighted normal.
layout(std140, set = 1, binding = 1) uniform CharacterLighting
{
    layout(offset = 48) vec4 tint;
    vec4 linear;
    vec4 square;
    vec4 crossTerms;
};

void main()
{
    FoundryInstance object = FoundryObject();
    mat3x4 skin = SkinMatrix(object.Current, object.Joints);
    vec3 position = vec4(skinPosition, 1.0) * skin;
    vec3 direction = vec4(SkinNormal(), 0.0) * skin;
    gl_Position = foundryView.Clip * FoundryPosition(object.Current, position);
    float light = dot(linear, vec4(direction, 1.0)) + dot(square.xyz, direction * direction) + dot(crossTerms.xyz, direction * direction.yzx);
    diffuse = tint.rgb * clamp(light, 0.0, 1.0);
    uv = skinUV;
#ifdef FOUNDRY_VELOCITY
    vec3 previous = position;
    if (object.History != 0u && object.Previous != object.Current)
        previous = SkinTransform(object.Previous, object.Joints, vec4(skinPosition, 1.0));
    FoundryVelocity(previous);
#endif
}
