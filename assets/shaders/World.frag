#version 450
#extension GL_GOOGLE_include_directive : require

#include "foundry/graphics/Fog.glsl"

#include "foundry/graphics/VelocityOutput.glsl"

layout(set = 0, binding = 2) uniform sampler2D base;
layout(set = 0, binding = 3) uniform sampler2D lighting;
layout(std140, set = 1, binding = 1) uniform Atmosphere
{
    FoundryFog fog;
};
layout(location = 0) in vec4 uv;
layout(location = 0) out vec4 color;

void main()
{
    // Light maps store subtractive colour in RGB and diffuse intensity in alpha.
    vec4 light = texture(lighting, uv.zw);
    vec3 albedo = texture(base, uv.xy).rgb;
    color = vec4(max(albedo - light.rgb, vec3(0.0)) * light.a, 1.0);
    color.rgb = FoundryApplyFog(fog, color.rgb);
#ifdef FOUNDRY_VELOCITY
    FoundryWriteVelocity(0.0);
#endif
}
