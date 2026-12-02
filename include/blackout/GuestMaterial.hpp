#pragma once
#include <array>
#include <cstdint>

namespace blackout
{
    struct GuestMaterial
    {
        // Supply sampleMaterial(Texture2D, SamplerState, float2 uv) for a module-owned
        // 2D texture before binding it. The host copies the HLSL and releases it when
        // the texture is retired through GuestGraphicsMemory.
        bool (*Attach)(std::uint32_t texture, const char* hlsl);

        bool attach(std::uint32_t texture, const char* hlsl) const
        {
            return Attach(texture, hlsl);
        }
    };

    // Per-material pixel shader constants. A draw snapshots the four values together.
    // Shaders may use materialParameters() when BLACKOUT_MATERIAL_PARAMETERS is defined.
    struct GuestMaterialParameters
    {
        using Values = std::array<float, 4>;
        bool (*Set)(std::uint32_t texture, const Values& values);

        bool set(std::uint32_t texture, const Values& values) const
        {
            return Set(texture, values);
        }
    };

    inline constexpr char GuestMaterialParametersService[] = "guest.texture.material.parameters.1";
    inline constexpr char GuestMaterialService[] = "guest.texture.material.1";
}
