#include <blackout/mods/VersionRange.hpp>

#include <algorithm>
#include <ranges>

namespace blackout::mods
{
    bool VersionRange::Bound::holds(const ModVersion& version) const
    {
        switch (Test)
        {
        case Comparison::Equal:
            return version == Version;
        case Comparison::Greater:
            return version > Version;
        case Comparison::GreaterOrEqual:
            return version >= Version;
        case Comparison::Less:
            return version < Version;
        case Comparison::LessOrEqual:
            return version <= Version;
        }
        return false;
    }

    std::optional<VersionRange> VersionRange::parse(std::string_view text)
    {
        VersionRange range;
        range.m_Text = text;
        for (const auto alternative : std::views::split(text, std::string_view("||")))
        {
            std::vector<Bound>& bounds = range.m_Alternatives.emplace_back();
            bool any = false;
            for (const auto part : std::views::split(std::string_view(alternative), ' '))
            {
                const std::string_view word(part);
                if (word.empty())
                {
                    continue;
                }
                any = true;
                if (word == "*")
                {
                    continue;
                }
                const std::size_t split = word.find_first_not_of("<>=~^");
                if (split == std::string_view::npos)
                {
                    return std::nullopt;
                }
                const std::string_view test = word.substr(0, split);
                const std::optional<ModVersion> version = ModVersion::parse(word.substr(split));
                if (!version)
                {
                    return std::nullopt;
                }
                if (test == "^" || test == "~")
                {
                    ModVersion upper = { version->Major, version->Minor + 1, 0, {} };
                    if (test == "^" && version->Major != 0)
                    {
                        upper = { version->Major + 1, 0, 0, {} };
                    }
                    else if (test == "^" && version->Minor == 0)
                    {
                        upper = { 0, 0, version->Patch + 1, {} };
                    }
                    bounds.push_back({ Comparison::GreaterOrEqual, *version });
                    bounds.push_back({ Comparison::Less, upper });
                    continue;
                }
                constexpr std::pair<std::string_view, Comparison> tests[] = {
                    { "", Comparison::Equal },
                    { "=", Comparison::Equal },
                    { ">", Comparison::Greater },
                    { ">=", Comparison::GreaterOrEqual },
                    { "<", Comparison::Less },
                    { "<=", Comparison::LessOrEqual },
                };
                const auto found = std::ranges::find(tests, test, &std::pair<std::string_view, Comparison>::first);
                if (found == std::ranges::end(tests))
                {
                    return std::nullopt;
                }
                bounds.push_back({ found->second, *version });
            }
            if (!any)
            {
                return std::nullopt;
            }
        }
        return range;
    }

    bool VersionRange::matches(const ModVersion& version) const
    {
        return std::ranges::any_of(m_Alternatives, [&version](const std::vector<Bound>& bounds)
        {
            const bool preReleaseAllowed = version.PreRelease.empty() || std::ranges::any_of(bounds, [&version](const Bound& bound)
            {
                return !bound.Version.PreRelease.empty() && bound.Version.Major == version.Major && bound.Version.Minor == version.Minor && bound.Version.Patch == version.Patch;
            });
            return preReleaseAllowed && std::ranges::all_of(bounds, [&version](const Bound& bound)
            {
                return bound.holds(version);
            });
        });
    }
}
