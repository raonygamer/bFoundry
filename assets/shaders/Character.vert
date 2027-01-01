#version 450
#extension GL_GOOGLE_include_directive : require

#include "foundry/display/Skinning.glsl"

layout(location = 0) out vec2 uv;
layout(location = 1) out vec3 normal;

void main()
{
    FoundryInstance object = FoundryObject();
    vec3 position = SkinTransform(object.Current, object.Joints, vec4(skinPosition, 1.0));
    vec3 direction = SkinTransform(object.Current, object.Joints, vec4(SkinNormal(), 0.0));
    gl_Position = foundryView.Clip * FoundryPosition(object.Current, position);
    normal = FoundryTransform(object.Current, vec4(direction, 0.0));
    uv = skinUV;
}
