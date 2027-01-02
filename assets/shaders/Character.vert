#version 450
#extension GL_GOOGLE_include_directive : require

#include "foundry/display/Skinning.glsl"

#include "foundry/graphics/Velocity.glsl"

layout(location = 0) out vec2 uv;
layout(location = 1) out vec3 normal;

void main()
{
    FoundryInstance object = FoundryObject();
    mat3x4 skin = SkinMatrix(object.Current, object.Joints);
    vec3 position = vec4(skinPosition, 1.0) * skin;
    vec3 direction = vec4(SkinNormal(), 0.0) * skin;
    gl_Position = foundryView.Clip * FoundryPosition(object.Current, position);
    normal = FoundryTransform(object.Current, vec4(direction, 0.0));
    uv = skinUV;
#ifdef FOUNDRY_VELOCITY
    vec3 previous = position;
    if (object.History != 0u && object.Previous != object.Current)
        previous = SkinTransform(object.Previous, object.Joints, vec4(skinPosition, 1.0));
    FoundryVelocity(previous);
#endif
}
