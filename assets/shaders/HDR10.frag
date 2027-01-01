#version 450

layout(set = 0, binding = 2) uniform sampler2D image;
layout(std140, set = 1, binding = 1) uniform OutputSettings
{
    float paperWhite;
    float peak;
    float expand;
};
layout(location = 0) out vec4 result;

void main()
{
    vec3 source = texelFetch(image, ivec2(gl_FragCoord.xy), 0).rgb;
    vec3 linear = pow(clamp(source, 0.0, 1.0), vec3(2.2));

    // Expand luminance without changing hue, then limit each channel to the display peak.
    float luminance = dot(linear, vec3(0.2126, 0.7152, 0.0722));
    float lift = expand * luminance * (1.0 - min(paperWhite / peak, 1.0));
    vec3 nits = min(linear * (paperWhite / (1.0 - lift)), vec3(peak));

    // BT.709 to BT.2020, followed by SMPTE ST 2084 absolute luminance encoding.
    const mat3 to2020 = mat3(0.6274, 0.0691, 0.0164,
                             0.3293, 0.9195, 0.0880,
                             0.0433, 0.0114, 0.8956);
    vec3 y = pow(clamp((to2020 * nits) / 10000.0, 0.0, 1.0), vec3(0.1593017578125));
    result = vec4(pow((0.8359375 + y * 18.8515625) / (1.0 + y * 18.6875), vec3(78.84375)), 1.0);
}
