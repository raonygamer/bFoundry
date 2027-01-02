#version 450

struct Beam
{
    vec4 start;
    vec4 end;
};

layout(std140, set = 1, binding = 0) uniform Tracers
{
    mat4 clip;
    Beam beams[18];
};

layout(location = 0) out vec2 uv;
layout(location = 1) flat out vec4 tint;

void main()
{
    Beam beam = beams[gl_InstanceIndex];
    int kind = int(beam.start.w);
    vec3 delta = beam.start.xyz - beam.end.xyz;
    float length2 = dot(delta, delta);
    if (length2 <= 0.0)
    {
        gl_Position = vec4(0.0, 0.0, -1.0, 1.0);
        return;
    }
    // USA 0x165547 normalizes the direction only. Both planes narrow near the axis switch.
    vec3 direction = delta * inversesqrt(length2);
    vec3 axis = abs(direction.y) > 0.9 ? vec3(1, 0, 0) : vec3(0, 1, 0);
    vec3 side = cross(direction, axis);
    if (gl_VertexIndex >= 4)
        side = cross(side, direction);
    float radius = kind == 0 ? 0.03 : kind == 1 ? 0.04 : 0.01;
    int corner = gl_VertexIndex & 3;
    bool first = corner < 2;
    bool positive = corner == 0 || corner == 3;
    vec3 center = first ? beam.start.xyz : beam.end.xyz;
    gl_Position = clip * vec4(center + (positive ? radius : -radius) * side, 1.0);

    float u = first ? 0.0 : (kind == 2 ? 1.0 : 0.6667);
    if (kind != 2)
        u -= 0.25 * max(0.0, 2.0 - beam.end.w);
    uv = vec2(u, positive ? 0.0 : 1.0);
    // Quantized tints from 0x165450, doubled by the vertex program at 0x2AC848.
    tint = (kind == 1 ? vec4(44, 44, 44, 38) : vec4(64, 64, 64, 76)) * (2.0 / 255.0);
}
