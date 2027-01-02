#version 450

layout(set = 0, binding = 2) uniform sampler2D scene;
layout(std140, set = 1, binding = 1) uniform Tint
{
    vec4 environment;
    vec4 transient;
};

layout(location = 0) out vec4 result;

vec3 applyLayer(vec3 rgb, vec4 layer)
{
    // The source intensity for both layers is the green channel of the current picture.
    // Round at each eight-bit layer boundary, including the input to the next filter.
    vec3 blended = rgb * layer.a + rgb.g * layer.rgb;
    return roundEven(clamp(blended, 0.0, 1.0) * 255.0) / 255.0;
}

void main()
{
    vec4 source = texelFetch(scene, ivec2(gl_FragCoord.xy), 0);
    vec3 rgb = applyLayer(source.rgb, environment);
    if (transient != vec4(0.0, 0.0, 0.0, 1.0))
        rgb = applyLayer(rgb, transient);
    result = vec4(rgb, source.a);
}
