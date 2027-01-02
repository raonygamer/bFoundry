#ifndef FOUNDRY_SKINNING_GLSL
#define FOUNDRY_SKINNING_GLSL

#include "foundry/graphics/Scene.glsl"
#include "foundry/display/Normal.glsl"

// Native input for the title's 36-byte skinned mesh stream. Keep joint offsets packed on upload.
layout(location = 0) in vec3 skinPosition;
layout(location = 1) in vec4 skinWeights;
layout(location = 2) in uvec2 skinJointRows;
layout(location = 3) in uint skinNormal;
layout(location = 4) in vec2 skinUV;

vec3 SkinNormal()
{
    return SurfaceNormal(skinNormal);
}

// The title uses row offsets, three per joint. Its shader accumulates byte weights without renormalizing.
mat3x4 SkinMatrix(uint world, uint count)
{
    uvec4 offsets = uvec4(skinJointRows.x & 65535u, skinJointRows.x >> 16u,
                          skinJointRows.y & 65535u, skinJointRows.y >> 16u);
    mat3x4 result = mat3x4(0.0);
    for (uint i = 0u; i < 4u; ++i)
    {
        if (skinWeights[i] > 0.0 && offsets[i] + 2u < count * 3u)
        {
            uint row = (world + 1u) * 3u + offsets[i];
            result += skinWeights[i] * mat3x4(foundryTransforms.Rows[row], foundryTransforms.Rows[row + 1u], foundryTransforms.Rows[row + 2u]);
        }
    }
    return result;
}

vec3 SkinTransform(uint world, uint count, vec4 value)
{
    return value * SkinMatrix(world, count);
}

#endif
