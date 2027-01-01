#version 450

layout(location = 0) in vec3 normal;
layout(location = 0) out vec4 color;

void main()
{
    float diffuse = max(dot(normalize(normal), normalize(vec3(-0.3, 0.8, -0.5))), 0.0);
    color = vec4(vec3(0.16 + 0.62 * diffuse), 1.0);
}
