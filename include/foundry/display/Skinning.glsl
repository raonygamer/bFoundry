#ifndef FOUNDRY_SKINNING_GLSL
#define FOUNDRY_SKINNING_GLSL

#include "foundry/graphics/Scene.glsl"

// Native input for the title's 36-byte skinned mesh stream. Keep joint offsets packed on upload.
layout(location = 0) in vec3 skinPosition;
layout(location = 1) in vec4 skinWeights;
layout(location = 2) in uvec2 skinJointRows;
layout(location = 3) in uint skinNormal;
layout(location = 4) in vec2 skinUV;

vec3 SkinNormal()
{
    int bits = int(skinNormal);
    vec3 components = vec3(bitfieldExtract(bits, 0, 11), bitfieldExtract(bits, 11, 11), bitfieldExtract(bits, 22, 10));
    return max(components / vec3(1023.0, 1023.0, 511.0), vec3(-1.0));
}

// The title uses row offsets, three per joint. Its shader accumulates byte weights without renormalizing.
vec3 SkinTransform(uint world, uint count, vec4 value)
{
    uvec4 offsets = uvec4(skinJointRows.x & 65535u, skinJointRows.x >> 16u,
                          skinJointRows.y & 65535u, skinJointRows.y >> 16u);
    vec3 result = vec3(0.0);
    for (uint i = 0u; i < 4u; ++i)
    {
        if (skinWeights[i] > 0.0 && offsets[i] < count * 3u)
            result += skinWeights[i] * FoundryTransform(world + 1u + offsets[i] / 3u, value);
    }
    return result;
}

#endif
