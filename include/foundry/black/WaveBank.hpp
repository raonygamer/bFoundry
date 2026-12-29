#pragma once

#include <foundry/Export.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

/// @file
/// Reading BLACK's unrelocated RenderWare wave dictionaries.
namespace black
{
    /// A view of the samples in a level .awd or a first-person .db and its companion .wdd.
    struct WaveBank
    {
        /// A wave's codec index on disc. USA 0x7E4D0 resolves the index to a driver GUID.
        enum class Codec : std::uint32_t
        {
            PCM = 1,   ///< Uncompressed PCM.
            ADPCM = 4, ///< Xbox ADPCM.
        };

        /// One named wave. Its storage belongs to the input file.
        struct Entry
        {
            std::uint64_t Key;               ///< Resource name encoded by BLACK.
            std::uint32_t Rate;              ///< Sample rate in Hz.
            Codec Encoding;                  ///< Driver codec index.
            std::uint8_t Bits;               ///< Bits per sample.
            std::uint8_t Channels;           ///< Channels per frame.
            std::span<const std::byte> Data; ///< Bounded sample bytes, excluding alignment padding.
        };

        /// Read a dictionary, checking the link chain, names and sample ranges before exposing any entries.
        /// @param file Complete bank or the dictionary at FirstPersonFile::SoundBank.
        /// @param samples Separate sample file for a split bank. Leave empty for an embedded bank.
        /// @return Named waves in dictionary order, or no value for malformed data.
        FOUNDRY_API static std::optional<std::vector<Entry>> Read(std::span<const std::byte> file, std::span<const std::byte> samples = {});

        /// Read the primary firing sound embedded before the split wave dictionary.
        /// @param file Complete unrelocated first-person weapon bundle.
        /// @param key Resource key to use for the unnamed PCM sample.
        /// @return The mono report backed by file, or no value for a missing or malformed section.
        FOUNDRY_API static std::optional<Entry> ReadReport(std::span<const std::byte> file, std::uint64_t key) noexcept;
    };
}
