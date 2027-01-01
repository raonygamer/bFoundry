#version 450

layout(std140, set = 1, binding = 0) uniform Camera
{
    mat4 clip;
};

layout(location = 0) out vec2 clouds;
layout(location = 1) out vec3 direction;

void main()
{
    // One instance spans two meridians of the 32-sector dome. The first row is its skirt.
    int row = gl_VertexIndex % 8;
    float u = float(gl_InstanceIndex + gl_VertexIndex / 8) / 32.0;
    float angle = fract(u) * 6.28318530718;
    float t = max(float(row - 1), 0.0) / 6.0;
    float radius = 1.0 - t * t;
    float y = row == 0 ? -0.25 : t * (2.0 - t);
    direction = vec3(radius * cos(angle), y, radius * sin(angle));
    clouds = vec2(2.0 * u, 1.0 - y / 0.85);

    // A direction has no translation. Place the dome on the far plane.
    gl_Position = (clip * vec4(direction, 0.0)).xyww;
}
