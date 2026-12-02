#pragma once

namespace decoders
{
    inline constexpr char VideoShader[] = R"(
cbuffer Conversion : register(b0) {
    uint Width, Height, YPitch, CPitch;
    uint UOffset, VOffset, ChromaStep, Slice;
    float YBias, YScale, CBias, CScale;
    float Red, Blue;
};
#ifdef HARDWARE
Texture2DArray<float> YPlane : register(t0);
Texture2DArray<float2> UVPlane : register(t1);
#else
ByteAddressBuffer Planes : register(t0);
float sampleByte(uint address) {
    return ((Planes.Load(address & ~3u) >> ((address & 3u) * 8u)) & 255u) / 255.0;
}
#endif
RWTexture2D<float4> RGB : register(u0);
[numthreads(16,16,1)]
void main(uint3 id : SV_DispatchThreadID) {
    uint2 p = id.xy;
    if (p.x >= Width || p.y >= Height) return;
#ifdef HARDWARE
    float y = YPlane.Load(int4(p,Slice,0));
    float2 uv = UVPlane.Load(int4(p/2,Slice,0));
#else
    float y = sampleByte(p.y*YPitch + p.x);
    uint c = (p.y/2)*CPitch + (p.x/2)*ChromaStep;
    float2 uv = float2(sampleByte(UOffset+c), sampleByte(VOffset+c));
#endif
    y = (y-YBias)*YScale;
    uv = (uv-CBias)*CScale;
    float r = y+2*(1-Red)*uv.y;
    float b = y+2*(1-Blue)*uv.x;
    RGB[p] = float4(r,(y-Red*r-Blue*b)/(1-Red-Blue),b,1);
}
)";
}
