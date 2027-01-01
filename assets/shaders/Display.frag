#version 450

layout(set = 0, binding = 2) uniform sampler2D image;
layout(std140, set = 1, binding = 1) uniform OutputSettings
{
    vec4 red;
    vec4 green;
    vec4 blue;
    vec4 curve;
};

layout(location = 0) out vec4 result;

void main()
{
    vec4 source = texelFetch(image, ivec2(gl_FragCoord.xy), 0);
    vec3 graded = source.rgb;
    if (curve != vec4(1.0))
        graded = clamp(pow(max(source.rgb, vec3(0.0)), vec3(curve.w)) * curve.rgb, 0.0, 1.0);
    vec3 filtered = vec3(dot(red.rgb, graded), dot(green.rgb, graded), dot(blue.rgb, graded));
    float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    result = vec4(filtered + (noise - 0.5) * red.w, source.a);
}
