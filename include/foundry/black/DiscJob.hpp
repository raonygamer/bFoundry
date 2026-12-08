#pragma once

#include <foundry/black/Black.hpp>

#include <foundry/Padding.hpp>

#include <cstddef>
#include <cstdint>

// BLACK's disc jobs (USA default.xbe).
namespace black
{
    using foundry::Padding;

    // A job in the disc thread's table, at [0x2D45D8] + 0x13C for each job. The disc
    // thread's runner (0x1FBBB0) finds a pending flag set, then reads the job.
    struct DiscJob
    {
        Padding<0x8> Unknown0;
        // Set to 1 as a read is asked for.
        std::uint32_t ReadStarting;
        Padding<0x110 - 0xC> UnknownC;
        // Called with the job and Argument as a read (0x1F7FAD) or a close (0x1FBC7F)
        // finishes; its signature is not known yet.
        GPointer<void> Callback;
        GPointer<void> Argument;
        // A read's destination, then its sizes and offset in bytes, as the sound streams
        // give them (0x147D4F).
        GPointer<std::byte> ReadBuffer;
        Padding<0x124 - 0x11C> Unknown11C;
        std::uint32_t ReadSize;
        std::uint32_t ReadOffset;
        std::uint32_t ReadLength;
        Padding<0x135 - 0x130> Unknown130;
        std::uint8_t ReadPending;
        // Set while the job's file is the sound streams' (0x147CEE).
        std::uint8_t Open;
        std::uint8_t ClosePending;
        // Cleared as a read is asked for.
        std::uint8_t ReadState;
    };

    static_assert(offsetof(DiscJob, ReadStarting) == 0x8);
    static_assert(offsetof(DiscJob, Callback) == 0x110 && offsetof(DiscJob, Argument) == 0x114 && offsetof(DiscJob, ReadBuffer) == 0x118);
    static_assert(offsetof(DiscJob, ReadSize) == 0x124 && offsetof(DiscJob, ReadOffset) == 0x128 && offsetof(DiscJob, ReadLength) == 0x12C);
    static_assert(offsetof(DiscJob, ReadPending) == 0x135 && offsetof(DiscJob, Open) == 0x136 && offsetof(DiscJob, ClosePending) == 0x137 && offsetof(DiscJob, ReadState) == 0x138);
}
