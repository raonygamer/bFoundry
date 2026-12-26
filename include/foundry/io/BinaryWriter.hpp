#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstdint>
#include <span>
#include <string_view>
#include <type_traits>

namespace foundry::io
{
    /// Writes explicitly sized fields in little-endian order without object padding.
    /// @tparam TStream Storage providing Write(span), Fail and IsValid.
    template <typename TStream>
    class BinaryWriter
    {
    public:
        /// @param destination Borrowed through all writes.
        explicit BinaryWriter(TStream& destination) noexcept :
            stream(destination)
        {
        }

        /// @return Whether all preceding writes succeeded.
        bool IsValid() const noexcept
        {
            return stream.IsValid();
        }

        /// @param bytes Verbatim bytes without a size prefix.
        /// @return False on insufficient space.
        bool WriteBytes(std::span<const std::uint8_t> bytes)
        {
            return stream.Write(bytes);
        }

        /// @tparam T Arithmetic type or enum with a fixed underlying representation.
        /// @param value Field to append. Booleans occupy one byte.
        /// @return False on insufficient space.
        template <typename T>
            requires(std::is_integral_v<T> || std::is_enum_v<T> || std::same_as<T, float> || std::same_as<T, double>)
        bool Write(T value)
        {
            if constexpr (std::same_as<T, bool>)
                return Write(static_cast<std::uint8_t>(value));
            else
            {
                auto bytes = std::bit_cast<std::array<std::uint8_t, sizeof(T)>>(value);
                if constexpr (std::endian::native == std::endian::big)
                    std::ranges::reverse(bytes);
                return WriteBytes(bytes);
            }
        }

        /// @tparam T Unsigned integer type.
        /// @param value Value encoded in the shortest unsigned LEB128 form.
        /// @return False on insufficient space.
        template <std::unsigned_integral T>
            requires(!std::same_as<T, bool>)
        bool WriteVarUInt(T value)
        {
            do
            {
                const auto group = static_cast<std::uint8_t>(value & 127);
                value >>= 7;
                if (!Write(static_cast<std::uint8_t>(group | (value ? 128 : 0))))
                    return false;
            }
            while (value);
            return true;
        }

        /// @tparam T Signed integer type.
        /// @param value Zigzag-encoded integer.
        /// @return False on insufficient space.
        template <std::signed_integral T>
        bool WriteVarInt(T value)
        {
            using U = std::make_unsigned_t<T>;
            const auto bits = static_cast<U>(value);
            return WriteVarUInt(static_cast<U>((bits << 1) ^ static_cast<U>(-(value < 0))));
        }

        /// @param text Bytes preceded by a variable-length 32-bit count.
        /// @param limit Maximum byte length accepted by the protocol.
        /// @return False on a size violation or insufficient space.
        bool Write(std::string_view text, std::uint32_t limit)
        {
            if (text.size() > limit)
                return stream.Fail();
            return WriteVarUInt(static_cast<std::uint32_t>(text.size())) &&
                   WriteBytes({ reinterpret_cast<const std::uint8_t*>(text.data()), text.size() });
        }

        /// @tparam T A value providing Write on this writer.
        /// @param value Nested record.
        /// @return False when the record fails to serialize.
        template <typename T>
            requires requires(const T& v, BinaryWriter& w) { { v.Write(w) } -> std::same_as<bool>; }
        bool Write(const T& value)
        {
            return value.Write(*this) || stream.Fail();
        }

        /// @tparam T Element format.
        /// @tparam Size Fixed element count.
        /// @param values Elements written in order without a count.
        /// @return False if any write failed.
        template <typename T, std::size_t Size>
        bool Write(const std::array<T, Size>& values)
        {
            if constexpr (std::same_as<T, std::uint8_t>)
                return WriteBytes(values);
            for (const auto& value : values)
                if (!Write(value))
                    return false;
            return IsValid();
        }

    private:
        TStream& stream; ///< Storage owned by the caller.
    };
}
