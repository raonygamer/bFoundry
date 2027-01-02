#ifndef FOUNDRY_REACTIVE_GLSL
#define FOUNDRY_REACTIVE_GLSL

// Translucency and deformation without a matching prior surface.
#ifdef FOUNDRY_VELOCITY
layout(location = 2) out vec4 foundryMotion;
void FoundryReactive()
{
    foundryMotion = vec4(0.0, 0.0, 0.0, 1.0);
}
#endif

#endif
