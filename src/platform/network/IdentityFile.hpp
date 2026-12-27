#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>

namespace foundry::network::detail
{
    /// @param file Profile credential, inside a private user directory.
    /// @param buffer Bounded DER destination.
    /// @return Length, zero if absent or no value if inaccessible or invalid.
    std::optional<std::size_t> ReadIdentity(const std::filesystem::path& file, std::span<std::uint8_t> buffer);

    /// @param file Profile credential to create exclusively.
    /// @param bytes DER private key.
    /// @return True only after a complete write. Existing files are never overwritten.
    bool WriteIdentity(const std::filesystem::path& file, std::span<const std::uint8_t> bytes);
}
