#ifndef FOUNDRY_FOG_GLSL
#define FOUNDRY_FOG_GLSL

// Fragment data matching graphics::LinearFog in a std140 block.
struct FoundryFog
{
    vec3 Color;
    float Opacity;
    float Start;
    float Rate;
    vec2 Reserved;
};

// For a zero-to-one depth viewport, the ratio recovers clip Z before perspective division.
vec3 FoundryApplyFog(FoundryFog fog, vec3 color)
{
    float distanceZ = gl_FragCoord.z / gl_FragCoord.w;
    float weight = clamp((distanceZ - fog.Start) * fog.Rate, 0.0, fog.Opacity);
    return mix(color, fog.Color, weight);
}

#endif
