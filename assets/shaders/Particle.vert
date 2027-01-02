#version 450

struct Seed
{
    vec4 origin;
    vec4 velocity;
    vec4 variation;
};

layout(std140, set = 1, binding = 0) uniform Particles
{
    mat4 clip;
    vec4 colors[3];
    vec4 light[2];
    vec4 lightTime;
    vec4 motion;
    vec4 curve;
    vec4 spin;
    vec4 size;
    vec4 slope;
    vec4 depth;
    vec4 scale;
    vec4 bounds;
    Seed seeds[320];
};

layout(location = 0) out vec2 uv;
layout(location = 1) out vec4 tint;

void main()
{
    Seed seed = seeds[gl_InstanceIndex];
    float age = lightTime.w - seed.origin.w;
    float t = min(age, motion.w);
    float travel = curve.x * t * t + motion.z * max(age, motion.w) + motion.y * t - curve.y;
    vec3 position = seed.origin.xyz + seed.velocity.xyz * travel;
    position.y += motion.x * age * age;
    vec4 center = clip * vec4(position, 1.0);
    float z = center.w;
    gl_Position = vec4(0.0, 0.0, -1.0, 1.0);
    if (z <= depth.x || z >= depth.y)
        return;

    float fraction = age * curve.z;
    int segment = fraction < curve.w ? 0 : 1;
    float weight = segment == 0 ? fraction / curve.w : (fraction - curve.w) / (1.0 - curve.w);
    vec4 color = mix(colors[segment], colors[segment + 1], weight);
    float rise = depth.z == 0.0 ? 1.0 : (z - depth.x) * depth.z;
    float fall = depth.w == 0.0 ? 1.0 : (depth.y - z) * depth.w;
    color.a *= seed.variation.w * min(1.0, min(rise, fall));
    float diameter = mix(size[segment], size[segment + 1], weight);
    vec2 extent = scale.xy * (diameter * seed.variation.z / z);
    if (color.a <= slope.z || extent.x < bounds.x)
        return;
    if (extent.x > bounds.y)
        extent = bounds.yz;

    int corner = gl_VertexIndex;
    uv = vec2(corner >= 2, corner == 1 || corner == 2);
    vec2 offset = 2.0 * uv - 1.0;
    int mode = int(slope.w);
    float response = 0.0;
    if (mode >= 2)
    {
        t = min(age, spin.z);
        float angle = (spin.w * t * t + spin.y * max(age, spin.z) + spin.x * t + size.w) * seed.velocity.w + 2.35619449;
        float s = sin(angle);
        float c = cos(angle);
        response = 2.0 * s * c;
        if (mode >= 3)
        {
            vec2 axis = vec2(-s, c);
            // USA 0x15BD34 compresses only the second axis for fluttering sprites.
            offset = (corner & 1) == 0 ? axis : vec2(c, mode == 7 ? s * response : s);
            if (corner >= 2)
                offset = -offset;
            if (mode == 6)
                response = dot(vec3((bounds.w > 0.0 ? axis : offset) * slope.x, slope.y), lightTime.xyz);
        }
    }
    if (mode == 0 || mode == 3)
        color.rgb *= seed.variation.x;
    else
    {
        if (mode == 1 || mode == 4)
            response = dot(-normalize(vec3(center.xy / z * 2.0 * scale.zw, 1.0)), lightTime.xyz);
        color *= mix(light[0], light[1], seed.variation.x + seed.variation.y * response);
    }
    tint = trunc(clamp(color, 0.0, 1.0) * 255.0) / 255.0;
    gl_Position = center;
    gl_Position.xy += offset * extent * (2.0 * z);
}
