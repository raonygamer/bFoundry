#version 450

layout(std140, set = 1, binding = 0) uniform Camera
{
    vec4 projection;
    vec2 bounds;
    float opacity;
    float reduce;
};

layout(location = 0) out vec4 firstPair;
layout(location = 1) out vec4 secondPair;
layout(location = 2) flat out float weight;

vec2 sampleAt(vec2 corner, vec2 scale)
{
    vec2 center = projection.xy;
    if (reduce == 0.0)
        return center + (corner - center) * scale;

    // Clip the edges before interpolation. The projected centre can be outside the picture.
    vec2 low = vec2(0.0, bounds.x);
    vec2 high = vec2(1.0, bounds.y);
    vec2 a = max(low, center + (low - center) * scale);
    vec2 b = min(high, center + (high - center) * scale);
    return mix(a, b, corner);
}

void main()
{
    vec2 corner = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
    gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);
    // USA 0x174188 iterates -1.25. At 0x174F23 the return pass uses (-1.1)^3.
    vec2 exponent = vec2(reduce != 0.0 ? -1.25 : -1.331);
    vec2 scale = reduce != 0.0 ? projection.zw : pow(projection.zw, exponent);
    firstPair.xy = sampleAt(corner, scale);
    scale = pow(scale, exponent);
    firstPair.zw = sampleAt(corner, scale);
    scale = pow(scale, exponent);
    secondPair.xy = sampleAt(corner, scale);
    secondPair.zw = reduce != 0.0 ? sampleAt(corner, pow(scale, exponent)) : vec2(0.0);
    weight = opacity;
}
