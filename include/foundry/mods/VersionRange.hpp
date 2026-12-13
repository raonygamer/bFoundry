#pragma once

#include <foundry/Export.hpp>

#include <foundry/mods/ModVersion.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace foundry::mods
{
    /// Matches npm-style dependency expressions. Space-separated comparisons must all hold within an alternative.
    /// A bare version means equality, a caret keeps the first nonzero component, a tilde keeps the minor version
    /// and an asterisk permits any release. A prerelease needs a bound with a prerelease of the same major, minor
    /// and patch numbers.
    class FOUNDRY_API VersionRange
    {
    public:
        /// Expands shorthand into alternatives of explicit comparisons.
        ///
        /// @param text Manifest expression with alternatives separated by two vertical bars.
        /// @return Compiled range or no value for a malformed comparison, version or empty alternative.
        static std::optional<VersionRange> Parse(std::string_view text);

        /// Tests the alternatives and their prerelease restrictions.
        ///
        /// @param version Candidate release.
        /// @return True when every bound of at least one eligible alternative holds.
        bool Matches(const ModVersion& version) const;

        /// Preserves the manifest spelling for diagnostics.
        ///
        /// @return A reference into this range.
        const std::string& GetText() const noexcept
        {
            return text;
        }

    private:
        /// Relation of the candidate to a reference version.
        enum class Comparison
        {
            Equal,          ///< Exact match, ignoring build metadata.
            Greater,        ///< Exclusive lower limit.
            GreaterOrEqual, ///< Inclusive lower limit.
            Less,           ///< Exclusive upper limit.
            LessOrEqual,    ///< Inclusive upper limit.
        };

        /// One comparison in a conjunction.
        struct FOUNDRY_API Bound
        {
            Comparison Test;    ///< Required relation to the reference.
            ModVersion Version; ///< Reference release for the comparison.

            /// Evaluates only this constraint.
            ///
            /// @param version Candidate release.
            /// @return True when the comparison succeeds, before checking prerelease eligibility.
            bool Holds(const ModVersion& version) const;
        };

        std::string text; ///< Original expression before expansion.
        /// Alternatives, each of bounds that all must hold.
        std::vector<std::vector<Bound>> alternatives;
    };
}
