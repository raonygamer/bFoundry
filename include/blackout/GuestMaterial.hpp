#pragma once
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

    inline constexpr char GuestMaterialService[] = "guest.texture.material.1";
}
