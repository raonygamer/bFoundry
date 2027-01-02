#version 450

layout(set = 0, binding = 2) uniform sampler2D image;
layout(std140, set = 1, binding = 1) uniform Filter
{
    vec4 parameters;
};
layout(location = 0) in vec2 uv;
layout(location = 1) in vec4 color;
layout(location = 0) out vec4 result;

// The first level stores the source bitmap, cell directory and quadratic edges as BGRA words.
uint word(uint index)
{
    uint width = uint(textureSize(image, 0).x);
    return packUnorm4x8(texelFetch(image, ivec2(index % width, index / width), 0).bgra);
}

vec2 pair16(uint value)
{
    return vec2(value & 65535u, value >> 16);
}

vec2 point(uint index)
{
    return pair16(word(index)) / 128.0 - 1.0;
}

vec2 bezier(vec2 a, vec2 b, vec2 c, float t)
{
    return mix(mix(a, b, t), mix(b, c, t), t);
}

// Solve a monotone quadratic in one dimension. The rational form avoids cancellation.
float crossing(float a, float b, float c, float edge)
{
    if (a == c)
        return 0.0;
    float t = clamp((edge - a) / (c - a), 0.0, 1.0);
    if (t == 0.0 || t == 1.0)
        return t;
    float m = clamp((b - a) / (c - a), 0.0, 1.0);
    return t / (m + sqrt(mix(m * m, (1.0 - m) * (1.0 - m), t)));
}

float spanArea(vec2 a, vec2 b, vec2 c, bool filtered)
{
    if (a.y == c.y)
        return 0.0;
    if (!filtered)
    {
        if (min(a.y, c.y) > 0.0 || max(a.y, c.y) <= 0.0)
            return 0.0;
        float t = crossing(a.y, b.y, c.y, 0.0);
        return bezier(a, b, c, t).x > 0.0 ? sign(c.y - a.y) : 0.0;
    }
    float y0 = clamp(a.y, -0.5, 0.5);
    float y1 = clamp(c.y, -0.5, 0.5);
    if (y0 == y1 || max(a.x, c.x) <= -0.5)
        return 0.0;
    if (min(a.x, c.x) >= 0.5)
        return y1 - y0;
    if (a.x == c.x)
        return (a.x + 0.5) * (y1 - y0);

    float start = crossing(a.y, b.y, c.y, y0);
    float end = crossing(a.y, b.y, c.y, y1);
    float left = clamp(crossing(a.x, b.x, c.x, -0.5), start, end);
    float right = clamp(crossing(a.x, b.x, c.x, 0.5), start, end);
    float t0 = min(left, right);
    float t1 = max(left, right);
    vec2 p = bezier(a, b, c, t0);
    vec2 q = mix(mix(a, b, t0), mix(b, c, t0), t1);
    vec2 r = bezier(a, b, c, t1);
    float full = c.x > a.x ? y1 - r.y : p.y - y0;
    // Simpson integration of (x + 0.5) dy is exact for this clipped quadratic.
    float middle = (p.x + 2.0 * q.x + r.x) * 0.25 + 0.5;
    float area = (p.x + 0.5) * (q.y - p.y) + 2.0 * middle * (r.y - p.y) + (r.x + 0.5) * (r.y - q.y);
    return full + area / 3.0;
}

float turn(float a, float b, float c)
{
    float ab = b - a;
    float bc = c - b;
    return ab * bc < 0.0 ? ab / (ab - bc) : 1.0;
}

float curveArea(vec2 a, vec2 b, vec2 c, bool filtered)
{
    float edge = filtered ? 0.5 : 0.0;
    vec2 low = min(a, min(b, c));
    vec2 high = max(a, max(b, c));
    if (high.x <= -edge || high.y < -edge || low.y > edge)
        return 0.0;
    if (low.x > edge)
        return filtered ? clamp(c.y, -0.5, 0.5) - clamp(a.y, -0.5, 0.5) : float(c.y > 0.0) - float(a.y > 0.0);

    float tx = filtered ? turn(a.x, b.x, c.x) : 1.0;
    float ty = turn(a.y, b.y, c.y);
    float first = min(tx, ty);
    float second = max(tx, ty);
    if (first >= 1.0)
        return spanArea(a, b, c, filtered);
    vec2 p = mix(a, b, first);
    vec2 q = mix(b, c, first);
    vec2 split = mix(p, q, first);
    float area = spanArea(a, p, split, filtered);
    if (second <= first || second >= 1.0)
        return area + spanArea(split, q, c, filtered);
    float t = (second - first) / (1.0 - first);
    vec2 u = mix(split, q, t);
    vec2 v = mix(q, c, t);
    vec2 next = mix(u, v, t);
    return area + spanArea(split, u, next, filtered) + spanArea(next, v, c, filtered);
}

float coverage(uint record, vec2 p, vec2 dx, vec2 dy, float strength)
{
    mat2 basis = mat2(dx, dy);
    if (abs(determinant(basis)) < 1e-12)
        return 0.0;
    bool filtered = strength > 0.0;
    mat2 transform = inverse(basis) / (filtered ? strength : 1.0);
    float area = 0.0;
    uint count = word(record + 1u);
    for (uint i = 0u; i < count; ++i)
    {
        uint at = record + 2u + i * 3u;
        area += curveArea(transform * (point(at) - p), transform * (point(at + 1u) - p),
                          transform * (point(at + 2u) - p), filtered);
    }
    return min(abs(area), 1.0);
}

void main()
{
    ivec2 atlas = textureSize(image, 0);
    vec2 size = pair16(word(0u));
    uint tiles = word(1u);
    float extent = float(tiles & 65535u);
    uint shift = (tiles >> 16) & 15u;
    bool expanded = all(greaterThanEqual(uv, vec2(2.0)));
    vec2 anchor = floor(uv) - 2.0;
    vec2 inTile = fract(uv) * extent;
    vec2 scale = expanded ? vec2(extent) : size;
    vec2 dx = dFdx(uv) * scale;
    vec2 dy = dFdy(uv) * scale;
    vec2 p = expanded ? anchor + inTile - 4.0 : uv * size;
    uvec2 cell = uvec2(clamp(expanded ? anchor : floor(p), vec2(0.0), size - 1.0));
    uint directory = (1u + uint(size.y)) * uint(atlas.x);
    uint record = word(directory + cell.y * uint(size.x) + cell.x);
    if (record == 0u)
    {
        vec2 bitmap = clamp(p, vec2(0.5), size - 0.5) + vec2(0.0, 1.0);
        result = color * textureLod(image, bitmap / vec2(atlas), 0.0);
        return;
    }
    float strength = max(0.0, parameters.x);
    float tileScale = float(1u << shift);
    float level = log2(max(1e-12, max(length(dx), length(dy)) * tileScale * strength));
    float alpha;
    if (expanded && level >= 0.0 && level <= float(shift + 1u))
    {
        uint tile = word(record);
        vec2 origin = vec2(tile & 16383u, (tile >> 14) & 16383u);
        vec2 at = origin + (inTile - 2.0) * tileScale;
        alpha = textureLod(image, at / vec2(atlas), level)[(tile >> 28) & 3u];
    }
    else
        alpha = coverage(record, p, dx, dy, strength);
    result = color * vec4(1.0, 1.0, 1.0, mix(alpha, smoothstep(0.0, 1.0, alpha), parameters.y));
}
