#pragma once

#include <foundry/black/Black.hpp>

#include <foundry/Padding.hpp>

#include <cstddef>
#include <cstdint>

/// @file
/// BLACK's disc jobs (USA default.xbe).

namespace black
{
    using foundry::Padding;

    /// RenderWare's file slot, shared by the bank loader and its worker at 0xD04E0.
    /// @note Distinct from the streaming job table. Eleven slots of 0x160 bytes start
    ///       at the array passed to 0xD1710. Read setup is at 0xC57C0.
    struct WaveFile
    {
        static constexpr std::uint32_t Read = 2;  ///< Worker operation dispatched to 0xCC5AE.
        static constexpr std::uint32_t Ready = 1; ///< Completed operation in the polling method (0xC2160).
        Padding<0x20> Unknown0;                   ///< Methods, size and current position.
        std::uint32_t State;                      ///< Completion state observed by the bank loader.
        Padding<4> Unknown24;                     ///< Last error.
        std::uint32_t Asynchronous;               ///< Nonzero for reads served by the worker.
        Padding<0x38 - 0x2C> Unknown2C;           ///< File handle and open mode.
        std::uint32_t Remaining;                  ///< Bytes requested, decremented by the worker in 128 KiB steps.
        GPointer<std::byte> Destination;          ///< Cursor advanced by the actual number of bytes read.
        Padding<0x140 - 0x40> Unknown40;          ///< Other operation parameters.
        std::uint32_t Operation;                  ///< Command observed by 0xC1DD4. Zero when the final read has completed.
        Padding<0x160 - 0x144> Unknown144;        ///< Cancellation flag and service information.
    };

    static_assert(offsetof(WaveFile, State) == 0x20 && offsetof(WaveFile, Asynchronous) == 0x28);
    static_assert(offsetof(WaveFile, Remaining) == 0x38 && offsetof(WaveFile, Destination) == 0x3C);
    static_assert(offsetof(WaveFile, Operation) == 0x140 && sizeof(WaveFile) == 0x160);

    /// A job in the disc thread's table, at [0x2D45D8] + 0x13C for each job. The disc thread's runner (0x1FBBB0)
    /// finds a pending flag set, then reads the job.
    struct DiscJob
    {
        Padding<0x8> Unknown0; ///< Unmapped bytes before ReadStarting.
        /// Set to 1 as a read is asked for.
        std::uint32_t ReadStarting;
        Padding<0x110 - 0xC> UnknownC; ///< Unmapped bytes before Callback.
        /// Completion routine for the pending operation.
        ///
        /// @note Called with the job and Argument as a read (0x1F7FAD) or a close (0x1FBC7F) finishes; its
        ///       signature is not known yet.
        GPointer<void> Callback;
        GPointer<void> Argument; ///< Caller state passed alongside the job on completion.
        /// Destination in guest memory.
        ///
        /// @note A read's destination, then its sizes and offset in bytes, as the sound streams give them
        ///       (0x147D4F).
        GPointer<std::byte> ReadBuffer;
        Padding<0x124 - 0x11C> Unknown11C; ///< Unmapped bytes before ReadSize.
        std::uint32_t ReadSize;            ///< Size in bytes supplied in EDX by the general read.
        std::uint32_t ReadOffset;          ///< File position in bytes.
        std::uint32_t ReadLength;          ///< Length in bytes supplied with the file offset.
        Padding<0x135 - 0x130> Unknown130; ///< Unmapped bytes before ReadPending.
        std::uint8_t ReadPending;          ///< Signals that the disc thread may consume the read parameters.
        /// Marks a file owned by the sound streams.
        ///
        /// @note Set while the job's file is the sound streams' (0x147CEE).
        std::uint8_t Open;
        std::uint8_t ClosePending; ///< Signals that the disc thread may consume the close callback and argument.
        /// Cleared as a read is asked for.
        std::uint8_t ReadState;
    };

    static_assert(offsetof(DiscJob, ReadStarting) == 0x8);
    static_assert(offsetof(DiscJob, Callback) == 0x110 && offsetof(DiscJob, Argument) == 0x114 && offsetof(DiscJob, ReadBuffer) == 0x118);
    static_assert(offsetof(DiscJob, ReadSize) == 0x124 && offsetof(DiscJob, ReadOffset) == 0x128 && offsetof(DiscJob, ReadLength) == 0x12C);
    static_assert(offsetof(DiscJob, ReadPending) == 0x135 && offsetof(DiscJob, Open) == 0x136 && offsetof(DiscJob, ClosePending) == 0x137 && offsetof(DiscJob, ReadState) == 0x138);
}
