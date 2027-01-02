#ifndef FOUNDRY_VELOCITY_GLSL
#define FOUNDRY_VELOCITY_GLSL

// Include in the vertex stage after Scene.glsl. Keep both positions homogeneous
// through rasterization so varying vertex depths do not distort reprojection.
#ifdef FOUNDRY_VELOCITY
layout(location = 2) out vec3 foundryCurrentClip;
layout(location = 3) out vec3 foundryPreviousClip;

void FoundryVelocity(vec3 previousPosition)
{
    FoundryInstance instance = FoundryObject();
    foundryCurrentClip = gl_Position.xyw;
    foundryPreviousClip = instance.History != 0u
        ? (foundryView.PreviousClip * FoundryPosition(instance.Previous, previousPosition)).xyw
        : vec3(0.0);
}
#endif

#endif
