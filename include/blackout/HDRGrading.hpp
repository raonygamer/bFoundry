#pragma once

namespace blackout
{
    // Shapes SDR scene colour for an HDR display. The source defines
    // float3 gradeScene(float3 colour, float headroom): colour is linear with SDR white at 1, headroom is the
    // display peak over SDR white and at least 1. The interface drawn over the scene stays at SDR white.
    // The immutable source stays valid while the provider is leased.
    struct HDRGrading
    {
        const char* HLSL;
    };

    inline constexpr char HDRGradingService[] = "render.hdr.grading.1";
}
