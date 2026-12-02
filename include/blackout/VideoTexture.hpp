#pragma once
#include <cstdint>

struct ID3D12Device;
struct ID3D12Fence;
struct ID3D12Resource;

namespace blackout
{
    struct VideoTextureFrame
    {
        const std::uint8_t* Pixels;
        std::uint32_t Width, Height, Pitch;
        std::uint64_t Serial;
    };

    struct VideoTexture
    {
        bool (*Acquire)(std::uint32_t, VideoTextureFrame*);
        void (*Release)();

        bool acquire(std::uint32_t guestData, VideoTextureFrame& frame) const
        {
            return Acquire(guestData, &frame);
        }

        void release() const
        {
            Release();
        }
    };

    inline constexpr char VideoTextureService[] = "graphics.video-texture.1";

    struct VideoSurface
    {
        VideoTextureFrame Frame;
        ID3D12Resource* RGBA;
        ID3D12Fence* Ready;
        std::uint64_t FenceValue;
        void* Lease;
    };

    struct VideoSurfaceProvider
    {
        void (*SetDevice)(ID3D12Device*);
        bool (*Acquire)(std::uint32_t, VideoSurface*);
        void (*Release)(void*);

        void setDevice(ID3D12Device* device) const
        {
            SetDevice(device);
        }

        bool acquire(std::uint32_t guestData, VideoSurface& surface) const
        {
            return Acquire(guestData, &surface);
        }

        void release(void* lease) const
        {
            Release(lease);
        }
    };

    inline constexpr char VideoSurfaceService[] = "graphics.video-surface.2";
}
