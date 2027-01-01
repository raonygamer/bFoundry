#version 450

struct Patch
{
    vec4 origin;
    float coverage;
    float fadeScale;
    uint first;
    uint count;
};

layout(std140, set = 1, binding = 0) uniform Field
{
    mat4 clip;
    vec4 bend;
    vec4 wind;
    vec4 lighting;
    Patch patches[64];
};

layout(std430, set = 1, binding = 2) readonly buffer Placements
{
    uint samples[];
};

layout(location = 0) in vec3 position;
layout(location = 1) in uint placement;
layout(location = 2) in vec4 tint;
layout(location = 3) in vec2 baseUV;
layout(location = 0) out vec2 uv;
layout(location = 1) out vec4 diffuse;

void main()
{
    Patch group = patches[gl_InstanceIndex];
    uint index = placement & 65535u;
    vec4 sampleData = unpackUnorm4x8(samples[group.first + min(index, group.count - 1u)]);
    vec3 local = position + (sampleData.xyz * (255.0 / 127.0) - 1.0) * group.origin.w;
    float movement = (dot(local, wind.xyz) + 0.5) * (1.0 - tint.a);
    gl_Position = clip * vec4(group.origin.xyz + local + movement * bend.xyz, 1.0);
    float brightness = lighting.x + lighting.y * sampleData.w;
    float alpha = (group.coverage - float(index)) * group.fadeScale;
    diffuse = vec4(tint.rgb * brightness, clamp(alpha, 0.0, 1.0));
    uv = baseUV;
}
