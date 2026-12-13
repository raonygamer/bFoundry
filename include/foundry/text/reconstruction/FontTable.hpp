#pragma once

#include <cstdint>
#include <foundry/Export.hpp>
#include <string_view>
#include <vector>

namespace foundry::text
{
    /// Writes the big-endian fields of a TrueType table.
    class FOUNDRY_API FontTable
    {
    public:
        std::vector<std::uint8_t> Bytes; ///< Encoded table including any alignment padding.
        /// Appends a 16-bit word most significant byte first.
        ///
        /// @param value Integer whose low 16 bits are stored.
        void Word(int value);
        /// Appends a 32-bit word most significant byte first.
        ///
        /// @param value Word to store.
        void Wide(std::uint32_t value);
        /// Appends the tag bytes without a terminator.
        ///
        /// @param name Four-character table identifier.
        void Tag(std::string_view name);
        /// Appends zero bytes up to the next four-byte boundary.
        void Pad();
        /// Replaces a 32-bit field in the existing table.
        ///
        /// @throws std::out_of_range if any byte falls outside the table.
        /// @param at Byte offset of the first byte to replace.
        /// @param value Replacement word.
        void Patch(std::size_t at, std::uint32_t value);
        /// Sums the big-endian 32-bit words with implicit zero padding.
        ///
        /// @return Checksum modulo two to the power of 32.
        std::uint32_t GetChecksum() const;
    };
}
