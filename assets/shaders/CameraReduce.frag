#version 450

layout(set = 0, binding = 2) uniform sampler2D scene;
layout(location = 0) in vec4 firstPair;
layout(location = 1) in vec4 secondPair;
layout(location = 0) out vec4 color;

void main()
{
    // BLACK packs 0.5, 0.66 and 0.75 into byte constants at USA 0x174EB4.
    vec3 rgb = mix(texture(scene, firstPair.zw).rgb, texture(scene, firstPair.xy).rgb, 128.0 / 255.0);
    rgb = mix(texture(scene, secondPair.xy).rgb, rgb, 168.0 / 255.0);
    rgb = mix(texture(scene, secondPair.zw).rgb, rgb, 191.0 / 255.0);
    color = vec4(rgb, 1.0);
}
