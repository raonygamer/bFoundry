#version 450
#extension GL_GOOGLE_include_directive : require

#include "foundry/graphics/Fog.glsl"

#include "foundry/graphics/VelocityOutput.glsl"

layout(std140, set = 1, binding = 1) uniform Atmosphere
{
    FoundryFog fog;
};

layout(set = 0, binding = 2) uniform sampler2D base;
layout(set = 0, binding = 3) uniform sampler2D environment;
layout(location = 0) in vec4 uv;
layout(location = 1) in vec3 diffuse;
layout(location = 0) out vec4 color;

void main()
{
    // USA 0x2AA3F0 uses the base alpha for the reflection mask and outputs opaque alpha.
    vec4 surface = texture(base, uv.xy);
    vec3 reflected = texture(environment, uv.zw).rgb;
    vec3 lit = clamp(surface.rgb * diffuse + surface.a * reflected, 0.0, 1.0);
    color = vec4(FoundryApplyFog(fog, lit), 1.0);
#ifdef FOUNDRY_VELOCITY
    FoundryWriteVelocity(0.0);
#endif
}
