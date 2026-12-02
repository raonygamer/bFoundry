#pragma once
#include <blackout/GPointer.hpp>
#include <blackout/Padding.hpp>

namespace cinematics
{
    // US default.xbe. GetVideoDescriptor reads these three words at 0x23F275.
    struct DecoderDescriptor
    {
        blackout::Padding<0x40> Unknown;
        std::uint32_t Width, Height, AudioStreams;
    };

    struct Surface
    {
        std::uint32_t Common, Data;
    };

    struct OpenFrame
    {
        std::uint32_t ReturnAddress, Flags;
        blackout::GPointer<const char> Path;
        blackout::GPointer<blackout::GPointer<DecoderDescriptor>> Output;
    };

    struct HandleFrame
    {
        std::uint32_t ReturnAddress;
        blackout::GPointer<DecoderDescriptor> Handle;
    };

    struct NextFrame
    {
        std::uint32_t ReturnAddress;
        blackout::GPointer<DecoderDescriptor> Handle;
        blackout::GPointer<Surface> Destination;
        blackout::GPointer<std::uint32_t> Result, Milliseconds;
    };

    static_assert(offsetof(DecoderDescriptor, Width) == 0x40 && offsetof(DecoderDescriptor, AudioStreams) == 0x48);
    static_assert(offsetof(Surface, Data) == 4 && sizeof(OpenFrame) == 16 && sizeof(HandleFrame) == 8 && sizeof(NextFrame) == 20);

    struct XMV
    {
        static constexpr std::uint32_t Open = 0x23EC4D;
        static constexpr std::uint32_t Release = 0x23F191;
        static constexpr std::uint32_t Reset = 0x23F291;
        static constexpr std::uint32_t Next = 0x23F45C;
        static constexpr std::uint32_t FrameReady = 1, EndOfFile = 2;
    };
}
