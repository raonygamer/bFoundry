#ifndef FOUNDRY_REFLECTION_GLSL
#define FOUNDRY_REFLECTION_GLSL

// Shared by BLACK's rigid and skinned reflective materials.
layout(std140, set = 1, binding = 1) uniform Reflection
{
    // The fragment stage reads the first 32 bytes as FoundryFog.
    layout(offset = 32) vec4 tint;
    vec4 linear;
    vec4 square;
    vec4 crossTerms;
    vec4 eye;
    mat3 basis;
};

vec2 ReflectionUV(vec3 position, vec3 normal)
{
    // USA 0x2A9448 and 0x2A8FA8 both project the reflected ray onto the XZ disc.
    vec3 incident = position - eye.xyz;
    incident *= inversesqrt(max(dot(incident, incident), 1e-20));
    vec3 ray = basis * reflect(incident, normal);
    ray.y += 1.0;
    return ray.xz * (0.5 * inversesqrt(max(dot(ray, ray), 1e-20))) + 0.5;
}

vec3 ReflectionLight(vec3 normal)
{
    float light = dot(linear, vec4(normal, 1.0)) + dot(square.xyz, normal * normal) + dot(crossTerms.xyz, normal * normal.yzx);
    return tint.rgb * clamp(light, 0.0, 1.0);
}

#endif
