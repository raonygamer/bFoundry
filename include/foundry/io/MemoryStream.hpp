#pragma once

#include <cstdint>
#include <cstring>
#include <span>

/// Binary I/O over caller-owned storage.
namespace foundry::io
{
    /// Non-owning, bounded byte stream. A failed operation leaves the cursor
    /// in place and latches an error until the stream is reset.
    class MemoryStream
    {
    public:
        /// @param bytes Readable bytes that outlive the stream.
        explicit MemoryStream(std::span<const std::uint8_t> bytes) noexcept :
            data(bytes)
        {
        }

        /// @param buffer Mutable storage that outlives the stream.
        /// @return Stream writing directly into the supplied buffer.
        static MemoryStream Writable(std::span<std::uint8_t> buffer) noexcept
        {
            MemoryStream stream(buffer);
            stream.output = buffer;
            return stream;
        }

        /// @return Number of bytes consumed or produced so far.
        std::size_t GetPosition() const noexcept
        {
            return position;
        }

        /// @return Bytes left before the end of storage.
        std::size_t GetRemaining() const noexcept
        {
            return data.size() - position;
        }

        /// @return Whether every operation since the last reset succeeded.
        bool IsValid() const noexcept
        {
            return valid;
        }

        /// @return The prefix consumed or written, empty after a failure.
        std::span<const std::uint8_t> GetBytes() const noexcept
        {
            return valid ? data.first(position) : std::span<const std::uint8_t>();
        }

        /// Discards the error state and returns to the beginning without clearing storage.
        void Reset() noexcept
        {
            valid = true;
            position = 0;
        }

        /// @return False after marking the stream as failed.
        bool Fail() noexcept
        {
            valid = false;
            return false;
        }

        /// @param count Bytes to consume.
        /// @return Borrowed bytes, empty on failure. Use IsValid to distinguish a zero-length read.
        std::span<const std::uint8_t> Take(std::size_t count) noexcept
        {
            if (!valid || count > GetRemaining())
            {
                Fail();
                return {};
            }
            const auto bytes = data.subspan(position, count);
            position += count;
            return bytes;
        }

        /// @param bytes Complete destination.
        /// @return Whether the exact byte count was available.
        bool Read(std::span<std::uint8_t> bytes) noexcept
        {
            const auto source = Take(bytes.size());
            if (!source.empty())
                std::memmove(bytes.data(), source.data(), source.size());
            return valid;
        }

        /// @param bytes Complete source.
        /// @return False on a read-only stream or insufficient space.
        bool Write(std::span<const std::uint8_t> bytes) noexcept
        {
            if (!valid || !output.data() || bytes.size() > GetRemaining())
                return Fail();
            if (!bytes.empty())
                std::memmove(output.data() + position, bytes.data(), bytes.size());
            position += bytes.size();
            return true;
        }

    private:
        std::span<const std::uint8_t> data; ///< Source and extent.
        std::span<std::uint8_t> output;     ///< Writable alias when supplied.
        std::size_t position = 0;           ///< Offset of the next byte.
        bool valid = true;                  ///< Latched status of the stream.
    };
}
