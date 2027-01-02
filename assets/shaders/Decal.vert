#version 450

struct Mark
{
    vec4 center;
    vec3 normal;
    uint tint;
};

layout(std430, set = 1, binding = 2) readonly buffer Pool
{
    Mark marks[];
};

layout(std140, set = 1, binding = 0) uniform Camera
{
    mat4 clip;
    vec4 eye;
    vec4 rows[63];
};

layout(location = 0) out vec2 uv;
layout(location = 1) flat out vec4 color;

void main()
{
    Mark mark = marks[gl_InstanceIndex];
    int row = (gl_VertexIndex / 4) * 3;
    mat3 rotation = transpose(mat3(rows[row].xyz, rows[row + 1].xyz, rows[row + 2].xyz));
    vec3 origin = vec3(rows[row].w, rows[row + 1].w, rows[row + 2].w);
    vec3 delta = mark.center.xyz - transpose(rotation) * (eye.xyz - origin);
    float fraction = dot(delta, delta) * eye.w;
    if (dot(delta, mark.normal) >= 0.0 || fraction >= 1.0)
    {
        gl_Position = vec4(0.0, 0.0, -1.0, 1.0);
        return;
    }

    // USA 0x16A83A builds both tangents in the local frame, before attachment.
    vec3 axis = cross(mark.normal, vec3(0, 1, 0));
    if (dot(axis, axis) < 1e-12)
        axis = cross(mark.normal, vec3(0, 0, 1));
    vec3 right = normalize(axis) * mark.center.w;
    vec3 down = cross(mark.normal, right);
    const vec2 corners[4] = vec2[](vec2(0, 0), vec2(0, 1), vec2(1, 1), vec2(1, 0));
    vec2 corner = corners[gl_VertexIndex & 3];
    vec2 offset = corner * 2.0 - 1.0;
    vec3 position = mark.center.xyz + offset.x * right + offset.y * down;
    gl_Position = clip * vec4(rotation * position + origin, 1.0);

    uint cell = mark.tint & 255u;
    uv = (vec2(cell & 3u, cell >> 2u) + corner) * vec2(0.25, 0.125);
    float fade = floor((1.0 - fraction) * 255.9);
    // The program at USA 0x2A9AE8 doubles the packed diffuse colour before modulation.
    color = min(vec4(1.0), vec4(unpackUnorm4x8(mark.tint).wzy, fade / 255.0) * 2.0);
}
