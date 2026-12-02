#pragma once
#include <cstddef>
#include <cstdint>

namespace decoders::native
{
    enum class Operation : std::uint32_t
    {
        Identify,
        Open,
        Next,
        Seek,
        Close
    };
    enum class PixelFormat : std::uint32_t
    {
        NV12,
        P010
    };
    enum class Matrix : std::uint32_t
    {
        Default,
        BT709,
        BT2020
    };
    enum class Result : std::int32_t
    {
        Frame,
        End,
        Error,
        Skipped
    };
    inline constexpr std::uint64_t InterfaceID = 0x424C4B5600010000ull;

    struct OpenArgs
    {
        const char* Path;
        std::uint64_t Stream;
        std::int32_t StreamIndex;
        std::uint32_t Reserved;
    };

    struct SeekArgs
    {
        std::uint64_t Stream;
        std::int64_t Milliseconds;
    };

    struct FrameArgs
    {
        std::uint64_t Stream;
        std::int64_t Minimum, Timestamp;
        const std::uint8_t* Planes[2];
        std::int32_t Pitch[2], Width, Height;
        PixelFormat Format;
        Matrix ColorMatrix;
        std::uint32_t FullRange;
        Result Status;
    };

    static_assert(sizeof(OpenArgs) == 24 && sizeof(SeekArgs) == 16);
    static_assert(sizeof(FrameArgs) == 72 && offsetof(FrameArgs, Status) == 68);
}
