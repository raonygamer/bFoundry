#ifndef FOUNDRY_SCENE_GLSL
#define FOUNDRY_SCENE_GLSL

// Vertex stage interface for graphics::Provider::Draw. Indices address matrices, each stored as three rows.
struct FoundryInstance
{
    uint Current;
    uint Previous;
    uint Joints;
    uint History;
};

layout(std140, set = 1, binding = 0) uniform FoundryView
{
    mat4 Clip;
    mat4 PreviousClip;
    FoundryInstance Instances[512];
} foundryView;

layout(std430, set = 1, binding = 2) readonly buffer FoundryTransforms
{
    vec4 Rows[];
} foundryTransforms;

FoundryInstance FoundryObject()
{
    return foundryView.Instances[gl_InstanceIndex];
}

// Supply w = 1 for positions or 0 for directions.
vec3 FoundryTransform(uint matrixIndex, vec4 value)
{
    uint row = 3u * matrixIndex;
    return vec3(dot(foundryTransforms.Rows[row], value),
                dot(foundryTransforms.Rows[row + 1u], value),
                dot(foundryTransforms.Rows[row + 2u], value));
}

// Joint indices are local to this instance. Ignore missing influences and normalize the remaining weights.
vec3 FoundrySkin(uint world, uint count, vec4 value, uvec4 joints, vec4 weights)
{
    vec3 result = vec3(0.0);
    float total = 0.0;
    for (uint i = 0u; i < 4u; ++i)
    {
        if (joints[i] < count && weights[i] > 0.0)
        {
            result += weights[i] * FoundryTransform(world + 1u + joints[i], value);
            total += weights[i];
        }
    }
    return total > 0.0 ? result / total : value.xyz;
}

vec4 FoundryPosition(uint world, vec3 position)
{
    return vec4(FoundryTransform(world, vec4(position, 1.0)), 1.0);
}

vec4 FoundryPosition(uint world, uint count, vec3 position, uvec4 joints, vec4 weights)
{
    return FoundryPosition(world, FoundrySkin(world, count, vec4(position, 1.0), joints, weights));
}

#endif
