#version 450

layout(set = 0, binding = 2) uniform sampler2D reduced;
layout(location = 0) in vec4 firstPair;
layout(location = 1) in vec4 secondPair;
layout(location = 2) flat in float weight;
layout(location = 0) out vec4 color;

void main()
{
    vec3 rgb = mix(texture(reduced, firstPair.zw).rgb, texture(reduced, firstPair.xy).rgb, 128.0 / 255.0);
    rgb = mix(texture(reduced, secondPair.xy).rgb, rgb, 191.0 / 255.0);
    color = vec4(rgb, weight);
}
