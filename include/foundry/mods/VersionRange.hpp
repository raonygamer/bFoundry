#pragma once

#include <foundry/Export.hpp>

#include <foundry/mods/ModVersion.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace foundry::mods
{
    // The versions a dependency accepts, as npm writes them: comparisons (=, >, >=, <, <=,
    // or none for =) that all must hold, joined by spaces; ^ for the versions that keep the
    // first nonzero part, ~ for those that keep the minor version; * for any; and ||
    // between alternatives. A pre-release matches only a comparison with a pre-release of
    // the same major.minor.patch.
    class FOUNDRY_API VersionRange
    {
    public:
        static std::optional<VersionRange> Parse(std::string_view text);

        bool Matches(const ModVersion& version) const;

        // As the manifest wrote it.
        const std::string& GetText() const noexcept
        {
            return text;
        }

    private:
        enum class Comparison
        {
            Equal,
            Greater,
            GreaterOrEqual,
            Less,
            LessOrEqual,
        };

        struct FOUNDRY_API Bound
        {
            Comparison Test;
            ModVersion Version;

            bool Holds(const ModVersion& version) const;
        };

        std::string text;
        // Alternatives, each of bounds that all must hold.
        std::vector<std::vector<Bound>> alternatives;
    };
}
