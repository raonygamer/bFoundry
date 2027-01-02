#ifndef FOUNDRY_VELOCITY_OUTPUT_GLSL
#define FOUNDRY_VELOCITY_OUTPUT_GLSL

#ifdef FOUNDRY_VELOCITY
layout(location = 2) in vec3 foundryCurrentClip;
layout(location = 3) in vec3 foundryPreviousClip;
layout(location = 2) out vec4 foundryMotion;

// Normalized top-left UV displacement from this sample to its prior location.
void FoundryWriteVelocity(float reactive)
{
    bool valid = foundryPreviousClip.z > 0.0 && foundryCurrentClip.z > 0.0;
    vec2 delta = vec2(0.0);
    if (valid)
    {
        vec2 previous = foundryPreviousClip.xy / foundryPreviousClip.z;
        valid = all(lessThanEqual(abs(previous), vec2(1.0)));
        if (valid)
            delta = 0.5 * (previous - foundryCurrentClip.xy / foundryCurrentClip.z);
    }
    foundryMotion = vec4(delta, float(valid), reactive);
}
#endif

#endif
