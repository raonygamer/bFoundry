#version 450

struct Sample
{
    mat4 eye;
    vec4 timestamp;
};

struct Trail
{
    vec4 origin;
    vec4 velocity;
    vec4 tintBirth;
    vec4 rect;
    vec4 parameters;
};

layout(std140, set = 1, binding = 0) uniform Trails
{
    mat4 projection;
    Sample history[32];
    Trail particles[160];
};

layout(location = 0) out vec2 uv;
layout(location = 1) flat out vec3 tint;

vec3 endpoint(int index, Trail trail)
{
    float age = history[index].timestamp.x - trail.tintBirth.w;
    vec4 position = trail.origin + trail.velocity * age;
    // Both vertical trajectories experience the same acceleration.
    position.y = max(position.y, position.w) + trail.parameters.x * age * age;
    return (history[index].eye * vec4(position.xyz, 1.0)).xyz;
}

void main()
{
    Trail trail = particles[gl_InstanceIndex];
    int segment = gl_VertexIndex / 4;
    int corner = gl_VertexIndex % 4;
    vec3 a = endpoint(segment, trail);
    vec3 b = endpoint(segment + 1, trail);
    vec3 normal = cross(a, b - a);
    bool positive = corner == 0 || corner == 3;
    float scale = trail.parameters.y * inversesqrt(max(dot(normal, normal), 1e-20));
    vec3 eye = (corner < 2 ? a : b) + normal * (positive ? scale : -scale);
    gl_Position = projection * vec4(eye, 1.0);
    float elapsed = history[0].timestamp.x - history[segment + corner / 2].timestamp.x;
    uv = vec2(mix(trail.rect.x, trail.rect.z, elapsed * trail.parameters.z),
              positive ? trail.rect.y : trail.rect.w);
    tint = trail.tintBirth.rgb;
}
