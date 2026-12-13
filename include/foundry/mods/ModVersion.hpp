#pragma once

#include <foundry/Export.hpp>

#include <compare>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace foundry::mods
{
    /// A mod's version, as its manifest gives it: major.minor.patch, with a pre-release after a hyphen, which
    /// comes before the release, and build metadata after a plus, which does not count. Pre-releases compare as
    /// text.
    struct FOUNDRY_API ModVersion
    {
        std::uint32_t Major = 0; ///< Most significant numeric component, compared first.
        std::uint32_t Minor = 0; ///< Second numeric component within a major release.
        std::uint32_t Patch = 0; ///< Third numeric component within a minor release.
        std::string PreRelease;  ///< Text after the hyphen, empty for a final release.

        /// Parses three unsigned components and discards build metadata.
        ///
        /// @param text Manifest spelling including optional prerelease and build suffixes.
        /// @return Version or no value for malformed numbers, missing separators or an empty prerelease.
        static std::optional<ModVersion> Parse(std::string_view text);

        /// Orders the numeric components, then prereleases as text.
        ///
        /// @param other Version to compare against.
        /// @return Relative order, with the final release after its prereleases.
        std::strong_ordering operator<=>(const ModVersion& other) const;
        /// Compares version identity without build metadata.
        ///
        /// @param other Version to compare against.
        /// @return True for the same numeric components and prerelease.
        bool operator==(const ModVersion& other) const = default;
    };
}
