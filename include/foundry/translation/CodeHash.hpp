#pragma once

#include <bjit/guest/Memory.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

namespace foundry::translation
{
    /// Identifies a complete sequence, including the operands that differ between releases.
    ///
    /// @tparam Bytes Length of the verified instruction sequence.
    /// @param start First byte of the mapped title code.
    /// @return The sequence's 64-bit FNV-1a hash.
    template <std::size_t Bytes>
    std::uint64_t CodeHash(bjit::guest::Address start) noexcept
    {
        constexpr std::uint64_t FNVOffset = 14695981039346656037ULL;
        constexpr std::uint64_t FNVPrime = 1099511628211ULL;
        std::uint64_t hash = FNVOffset;
        for (const auto byte : bjit::guest::Load<std::array<std::uint8_t, Bytes>>(start))
        {
            hash = (hash ^ byte) * FNVPrime;
        }
        return hash;
    }
}
