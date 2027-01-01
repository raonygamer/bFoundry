#ifndef FOUNDRY_NORMAL_GLSL
#define FOUNDRY_NORMAL_GLSL

// Signed normalized components from the title's packed 11/11/10 stream.
vec3 SurfaceNormal(uint packedNormal)
{
    int bits = int(packedNormal);
    vec3 components = vec3(bitfieldExtract(bits, 0, 11), bitfieldExtract(bits, 11, 11), bitfieldExtract(bits, 22, 10));
    return max(components / vec3(1023.0, 1023.0, 511.0), vec3(-1.0));
}

#endif
