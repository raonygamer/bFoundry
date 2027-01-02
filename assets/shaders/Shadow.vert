#version 450

layout(std140, set = 1, binding = 0) uniform Camera
{
    mat4 clip;
};

layout(location = 0) in vec3 position;
layout(location = 1) in vec3 footprint;
layout(location = 0) out vec2 uv;
layout(location = 1) flat out float opacity;

void main()
{
    gl_Position = clip * vec4(position, 1.0);
    uv = position.xz - footprint.xy + 0.5;
    // USA 0x13A00 packs colour at 128 per unit. The vertex program at 0x2AC848 doubles it.
    opacity = min(1.0, floor(clamp(footprint.z, 0.0, 1.0) * 128.0) * (2.0 / 255.0));
}
