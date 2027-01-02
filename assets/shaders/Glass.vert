#version 450

layout(std430, set = 1, binding = 2) readonly buffer Geometry
{
    vec4 rows[];
};

layout(std140, set = 1, binding = 0) uniform Camera
{
    mat4 clip;
    vec3 eye;
    uint reflective;
    vec2 right;
    uint moving;
    uint reserved;
    uvec4 intact[256];
};

layout(location = 0) out vec3 uv;
layout(location = 1) out vec3 lighting;

void main()
{
    int instance = gl_InstanceIndex;
    if (moving == 0u && (intact[instance >> 7][(instance >> 5) & 3] & (1u << (instance & 31))) == 0u)
    {
        gl_Position = vec4(0.0, 0.0, -1.0, 1.0);
        return;
    }
    int base = instance * (moving == 0u ? 7 : 11);
    int corner = gl_VertexIndex;
    vec3 position = rows[base + 1 + corner].xyz;
    vec3 normal = rows[base].xyz;
    if (moving != 0u)
    {
        mat4 pose = mat4(rows[base + 7], rows[base + 8], rows[base + 9], rows[base + 10]);
        position = (pose * vec4(position, 1.0)).xyz;
        normal = mat3(pose) * normal;
    }
    gl_Position = clip * vec4(position, 1.0);
    if (reflective == 0u)
    {
        vec4 coords = rows[base + 5 + (corner >> 1)];
        uv = vec3((corner & 1) == 0 ? coords.xy : coords.zw, 1.0);
        lighting = vec3(0.0, 0.0, 1.0);
        return;
    }

    // USA 0x2A8DE0 projects the reflected eye ray onto the camera's horizontal axis.
    vec3 incident = normalize(position - eye);
    vec3 ray = reflect(incident, normal);
    uv = vec3(vec2(dot(ray.xz, right), -ray.y) * 0.5 + 0.5, 1.0) * gl_Position.w;
    float edge = 1.0 - abs(dot(incident, normal));
    float light = max(dot(ray, vec3(0.0, 0.7, -0.7)), 0.0);
    float highlight = pow(light, 10.0);
    lighting = vec3(highlight, max(highlight, 0.5 + 0.5 * edge * edge * edge * edge), 0.0);
}
