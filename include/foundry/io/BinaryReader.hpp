#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>

namespace foundry::io
{
    /// Reads little-endian fields with no dependence on native alignment.
    /// @tparam TStream Storage providing Read(span), Fail and IsValid. Strings
    ///         also require Take for a bounded borrowed view.
    template <typename TStream>
    class BinaryReader
    {
    public:
        /// @param source Stream borrowed for the duration of the reads.
        explicit BinaryReader(TStream& source) noexcept :
            stream(source)
        {
        }

        /// @return Whether all preceding reads succeeded.
        bool IsValid() const noexcept
        {
            return stream.IsValid();
        }

        /// @return Number of unread bytes in the current stream.
        std::size_t GetRemaining() const noexcept
        {
            return stream.GetRemaining();
        }

        /// @param bytes Destination for a block without a count.
        /// @return False when the complete block is unavailable.
        bool ReadBytes(std::span<std::uint8_t> bytes)
        {
            return stream.Read(bytes);
        }

        /// @tparam T Arithmetic type or enum with a fixed underlying representation.
        /// @param value Destination. Validate application-specific enum values separately.
        /// @return False on truncation or an invalid boolean.
        template <typename T>
            requires(std::is_integral_v<T> || std::is_enum_v<T> || std::same_as<T, float> || std::same_as<T, double>)
        bool Read(T& value)
        {
            if constexpr (std::same_as<T, bool>)
            {
                std::uint8_t byte = 0;
                if (!Read(byte) || byte > 1)
                    return stream.Fail();
                value = byte != 0;
            }
            else
            {
                std::array<std::uint8_t, sizeof(T)> bytes;
                if (!ReadBytes(bytes))
                    return false;
                if constexpr (std::endian::native == std::endian::big)
                    std::ranges::reverse(bytes);
                value = std::bit_cast<T>(bytes);
            }
            return true;
        }

        /// @tparam T Unsigned destination type.
        /// @param value Unsigned LEB128 result.
        /// @return False for truncated, overlong or overflowing encodings.
        template <std::unsigned_integral T>
            requires(!std::same_as<T, bool>)
        bool ReadVarUInt(T& value)
        {
            T result = 0;
            for (unsigned shift = 0; shift < std::numeric_limits<T>::digits; shift += 7)
            {
                std::uint8_t byte = 0;
                if (!Read(byte))
                    return false;
                const auto group = static_cast<T>(byte & 127);
                if (group > (std::numeric_limits<T>::max() >> shift))
                    return stream.Fail();
                result |= static_cast<T>(group << shift);
                if (!(byte & 128))
                {
                    if (shift && !group)
                        return stream.Fail();
                    value = result;
                    return true;
                }
            }
            return stream.Fail();
        }

        /// @tparam T Signed destination type.
        /// @param value Decoded zigzag integer.
        /// @return False on invalid input.
        template <std::signed_integral T>
        bool ReadVarInt(T& value)
        {
            using U = std::make_unsigned_t<T>;
            U bits = 0;
            if (!ReadVarUInt(bits))
                return false;
            value = static_cast<T>((bits >> 1) ^ static_cast<U>(-(bits & 1)));
            return true;
        }

        /// @param text View valid while the underlying bytes remain intact.
        /// @param limit Maximum permitted byte count.
        /// @return False if the length or remaining storage is invalid.
        bool Read(std::string_view& text, std::uint32_t limit)
        {
            std::uint32_t size = 0;
            if (!ReadVarUInt(size) || size > limit)
                return stream.Fail();
            const auto bytes = stream.Take(size);
            if (!IsValid())
                return false;
            text = std::string_view(reinterpret_cast<const char*>(bytes.data()), size);
            return true;
        }

        /// @param text Receives a copy only after the complete field has been checked.
        /// @param limit Maximum permitted byte count.
        /// @return False on a malformed or incomplete field.
        bool Read(std::string& text, std::uint32_t limit)
        {
            std::string_view view;
            if (!Read(view, limit))
                return false;
            text.assign(view);
            return true;
        }

        /// @tparam T Record implementing Read on this reader.
        /// @param value Destination for the nested record.
        /// @return False if the record fails to deserialize.
        template <typename T>
            requires requires(T& v, BinaryReader& r) { { v.Read(r) } -> std::same_as<bool>; }
        bool Read(T& value)
        {
            return value.Read(*this) || stream.Fail();
        }

        /// @tparam T Type of each element.
        /// @tparam Size Count declared by the protocol.
        /// @param values Destination for exactly Size elements without a length prefix.
        /// @return False if any field could not be read.
        template <typename T, std::size_t Size>
        bool Read(std::array<T, Size>& values)
        {
            if constexpr (std::same_as<T, std::uint8_t>)
                return ReadBytes(values);
            for (auto& value : values)
                if (!Read(value))
                    return false;
            return IsValid();
        }

    private:
        TStream& stream; ///< Storage owned by the caller.
    };
}
