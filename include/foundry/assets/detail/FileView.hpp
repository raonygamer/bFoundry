#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>
#include <type_traits>

namespace foundry::assets
{
    /// A view of one file or self-relative record. Never dereferences unaligned disc data.
    class FileView
    {
    public:
        /// @param source Byte range, borrowed.
        explicit FileView(std::span<const std::byte> source) noexcept :
            bytes(source)
        {
        }

        /// @tparam T Record layout.
        /// @param offset First byte relative to this view.
        /// @param count Number of records.
        /// @return Whether all records fit.
        template <typename T>
        bool Has(std::size_t offset, std::size_t count = 1) const noexcept
        {
            return offset <= bytes.size() && count <= (bytes.size() - offset) / sizeof(T);
        }

        /// @tparam T Trivially copyable disc layout.
        /// @param offset Position within this record.
        /// @param value Receives one record if present.
        /// @return True on success.
        template <typename T>
        bool Read(std::size_t offset, T& value) const noexcept
        {
            static_assert(std::is_trivially_copyable_v<T>);
            if (!Has<T>(offset))
                return false;
            std::memcpy(&value, bytes.data() + offset, sizeof(T));
            return true;
        }

        /// @param offset Start of a bounded string.
        /// @param limit Buffer size including the terminator.
        /// @return Full name or an empty view for missing or unterminated data.
        std::string_view Name(std::size_t offset, std::size_t limit) const noexcept
        {
            if (offset >= bytes.size())
                return {};
            const auto* first = reinterpret_cast<const char*>(bytes.data() + offset);
            const auto length = std::min(limit, bytes.size() - offset);
            const auto* end = static_cast<const char*>(std::memchr(first, 0, length));
            if (!end)
                return {};
            return { first, static_cast<std::size_t>(end - first) };
        }

    private:
        std::span<const std::byte> bytes; ///< Borrowed from the mounted image.
    };
}
