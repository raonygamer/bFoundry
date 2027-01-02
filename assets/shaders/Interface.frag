#version 450

layout(set = 0, binding = 2) uniform sampler2D image;
layout(location = 0) in vec2 uv;
layout(location = 1) in vec4 color;
layout(location = 2) flat in float sampleImage;
layout(location = 0) out vec4 result;

void main()
{
    result = sampleImage != 0.0 ? texture(image, uv) * color : color;
}
