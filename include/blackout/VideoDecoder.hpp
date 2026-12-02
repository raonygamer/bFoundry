#pragma once
#include <cstddef>
#include <cstdint>

struct ID3D12Device;
struct ID3D12Fence;
struct ID3D12Resource;

namespace blackout
{
    enum class VideoResult : std::uint32_t
    {
        Frame,
        End,
        Error,
        Skipped
    };

    struct VideoFrame
    {
        const std::uint8_t* BGRA;
        std::uint32_t Width, Height, Pitch;
        std::int64_t Milliseconds;
    };

    // The decoded frame is valid until the next operation on this stream.
    struct VideoDecoder
    {
        void* (*Open)(const char*);
        VideoResult (*Next)(void*, VideoFrame*);
        bool (*Rewind)(void*);
        void (*Close)(void*);

        void* open(const char* path) const
        {
            return Open(path);
        }

        VideoResult next(void* stream, VideoFrame& frame) const
        {
            return Next(stream, &frame);
        }

        bool rewind(void* stream) const
        {
            return Rewind(stream);
        }

        void close(void* stream) const
        {
            Close(stream);
        }
    };

    inline constexpr char VideoDecoderService[] = "blackout-decoders.video.1";

    // Supply Reserve for caller-owned BGRA memory, or all GPU fields for a D3D12 surface.
    // Supplying both permits a memory fallback. Initialize GPUStorage to null, retain it
    // across calls, and release it with DestroyStorage after the last use of its surface.
    // Frame, RGBA, Ready and FenceValue describe only the current successful frame.
    struct VideoFrameTarget
    {
        void* Context;
        std::uint8_t* (*Reserve)(void*, std::size_t bytes);
        std::int64_t MinimumMilliseconds;
        ID3D12Device* Device;
        void** GPUStorage;
        ID3D12Resource** RGBA;
        void (**DestroyStorage)(void*);
        ID3D12Fence** Ready;
        std::uint64_t* FenceValue;

        std::uint8_t* reserve(std::size_t bytes) const
        {
            return Reserve ? Reserve(Context, bytes) : nullptr;
        }

        bool supportsSurface() const
        {
            return Device && GPUStorage && DestroyStorage && RGBA && Ready && FenceValue;
        }

        void clearSurface() const
        {
            if (RGBA)
                *RGBA = nullptr;
            if (Ready)
                *Ready = nullptr;
            if (FenceValue)
                *FenceValue = 0;
        }
    };

    struct VideoProperties
    {
        std::int64_t DurationMicroseconds;
        std::uint32_t Width, Height;
        std::int32_t RateNumerator, RateDenominator, StreamIndex;
    };

    struct BufferedVideoDecoder
    {
        VideoDecoder Streams;
        void* (*OpenOnDevice)(const char*, ID3D12Device*);
        VideoResult (*NextInto)(void*, VideoFrame*, const VideoFrameTarget*);
        bool (*Seek)(void*, std::int64_t milliseconds);
        VideoProperties (*Properties)(void*);

        bool seek(void* stream, std::int64_t milliseconds) const
        {
            return Seek(stream, milliseconds);
        }

        VideoProperties properties(void* stream) const
        {
            return Properties(stream);
        }

        void* openOnDevice(const char* path, ID3D12Device* device) const
        {
            return OpenOnDevice(path, device);
        }

        VideoResult nextInto(void* stream, VideoFrame& frame, const VideoFrameTarget& target) const
        {
            return NextInto(stream, &frame, &target);
        }
    };

    inline constexpr char BufferedVideoDecoderService[] = "blackout-decoders.video.2";
}
