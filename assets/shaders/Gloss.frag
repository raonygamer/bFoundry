#version 450
#extension GL_GOOGLE_include_directive : require

#include "foundry/graphics/Fog.glsl"

#include "foundry/graphics/VelocityOutput.glsl"

layout(set = 0, binding = 2) uniform sampler2D base;
layout(set = 0, binding = 3) uniform sampler2D lighting;
layout(set = 0, binding = 4) uniform sampler2D highlight;
layout(std140, set = 1, binding = 1) uniform Atmosphere
{
    FoundryFog fog;
};
layout(location = 0) in vec4 uv;
layout(location = 1) in vec3 gloss;
layout(location = 0) out vec4 color;

void main()
{
    vec4 light = texture(lighting, uv.zw);
    vec4 albedo = texture(base, uv.xy);
    vec3 diffuse = (albedo.rgb - light.rgb) * light.a;
    vec3 specular = texture(highlight, gloss.xy).rgb * (albedo.a * gloss.z);
    color = vec4(FoundryApplyFog(fog, clamp(diffuse + specular, 0.0, 1.0)), 1.0);
#ifdef FOUNDRY_VELOCITY
    FoundryWriteVelocity(0.0);
#endif
}
