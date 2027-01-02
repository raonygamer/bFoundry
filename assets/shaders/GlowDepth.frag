#version 450

layout(set = 0, binding = 2) uniform sampler2D sceneDepth;
layout(std140, set = 1, binding = 1) uniform Lens
{
    vec2 inverseSize;
};

layout(location = 0) out vec4 color;

void main()
{
    gl_FragDepth = texture(sceneDepth, gl_FragCoord.xy * inverseSize).r;
    color = vec4(0.0);
}
