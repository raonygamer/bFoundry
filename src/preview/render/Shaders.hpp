#pragma once

namespace preview
{
    // The level materials as the game combines them: a lit surface is (colour - lightmap.rgb) * lightmap.a
    // (pixel shader 0x2AA030), the others the colour times the vertex colour.
    inline constexpr char s_Shaders[] = R"(
    cbuffer View : register(b0) {float4 rowX, rowY, rowW; float4 depth;};
    cbuffer Surface : register(b1) {uint lit; float opacity; float hazeRed, hazeGreen, hazeBlue, hazeDensity; float brightness;};
    Texture2D colourMap : register(t0);
    Texture2D lightMap : register(t1);
    SamplerState surfaceSampler : register(s0);
    SamplerState clampSampler : register(s1);

    struct Vertex {float3 position : POSITION; float2 uv : TEXCOORD0; float2 lightUV : TEXCOORD1; float4 colour : COLOR0;};
    struct Fragment {float4 position : SV_POSITION; float2 uv : TEXCOORD0; float2 lightUV : TEXCOORD1; float4 colour : COLOR0; float distance : TEXCOORD2;};

    Fragment vsSurface(Vertex v) {
        Fragment f;
        float4 p = float4(v.position, 1);
        f.position = float4(dot(p, rowX), dot(p, rowY), depth.x, dot(p, rowW));
        f.uv = v.uv; f.lightUV = v.lightUV; f.colour = v.colour; f.distance = f.position.w;
        return f;
    }

    float4 shade(Fragment f) {
        float4 base = colourMap.Sample(surfaceSampler, f.uv);
        float4 c = base * f.colour;
        if (lit) {
            float4 light = lightMap.Sample(clampSampler, f.lightUV);
            c = float4(saturate(base.rgb - light.rgb) * light.a, base.a);
        }
        // distance haze towards the colour of the sky's horizon
        float haze = min(1 - exp(-max(f.distance - 10, 0) * hazeDensity), 0.45);
        c.rgb = lerp(c.rgb, float3(hazeRed, hazeGreen, hazeBlue), haze);
        return c;
    }

    float4 psOpaque(Fragment f) : SV_TARGET { return float4(shade(f).rgb, 1); }

    float4 psCutOut(Fragment f) : SV_TARGET {
        float4 c = shade(f);
        // sharpened to one pixel across the edge, which alpha to coverage then smooths over the samples
        c.a = saturate((c.a - 0.5) / max(fwidth(c.a), 1.0 / 255) + 0.5);
        clip(c.a - 1.0 / 255);
        return c;
    }

    float4 psBlended(Fragment f) : SV_TARGET { return shade(f); }

    // the sky behind everything: the level's gradient by direction, rows of the view's inverse in the constants
    struct Screen {float4 position : SV_POSITION; float2 ndc : TEXCOORD0;};

    Screen vsScreen(uint id : SV_VertexID) {
        Screen s;
        s.ndc = float2(id == 1 ? 3 : -1, id == 2 ? 3 : -1);
        s.position = float4(s.ndc, 0, 1);
        return s;
    }

    float4 psSky(Screen s) : SV_TARGET {
        float3 ray = normalize(rowW.xyz + s.ndc.x * rowX.xyz + s.ndc.y * rowY.xyz);
        float azimuth = atan2(ray.z, ray.x) / 6.28318530718;
        // the game's dome puts the horizon at v 0.766 and its top at 0.016
        float elevation = saturate(asin(clamp(ray.y, -1, 1)) / 1.57079632679);
        float2 uv = float2(azimuth, lerp(0.766, 0.016, elevation));
        return float4(colourMap.SampleLevel(surfaceSampler, uv, 0).rgb, 1);
    }

    float4 psCover(Screen s) : SV_TARGET { return float4(0, 0, 0, opacity); }

    float4 psComposite(Screen s) : SV_TARGET {
        float2 uv = s.ndc * float2(0.5, -0.5) + 0.5;
        float3 c = colourMap.SampleLevel(clampSampler, uv, 0).rgb;
        // the game brightens its finished frame; a soft curve stands in for that without clipping the sky
        c = (1 - exp(-c * 1.7)) / (1 - exp(-1.7));
        return float4(c * brightness, 1) * opacity;
    })";
}
