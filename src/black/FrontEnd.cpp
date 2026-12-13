#include <foundry/black/FrontEnd.hpp>

#include <algorithm>

namespace black
{
    namespace
    {
        /// Shared assets, audio and overlays excluded from the list of movies the front end can open as pages.
        constexpr std::array<std::string_view, 14> Parts = { "empty", "core", "corexbox", "common", "commonxbox", "feaudio", "paudio", "loading_screen", "loadoverlayblack", "loadoverlayhard", "loadoverlayeasy", "controllerdisconnected", "hitring", "sniperhud" };
    }

    bool FrontEnd::SamePage(std::string_view left, std::string_view right) noexcept
    {
        return std::ranges::equal(left, right, [](char a, char b)
        {
            const auto lower = [](char c)
            {
                return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
            };
            return lower(a) == lower(b);
        });
    }

    std::vector<std::string> FrontEnd::GetLoadedPages() const
    {
        std::vector<std::string> pages;
        for (const GPointer<const Container> container : Containers)
        {
            if (!container || container->Magic != Container::Signature || !container->Entries)
            {
                continue;
            }
            for (std::uint32_t index = 0; index < container->Count; index++)
            {
                const GPointer<const ContainerEntry> entry = container->Entries[index];
                const char* const name = entry ? entry->Name.Get() : nullptr;
                if (!name)
                {
                    continue;
                }
                const std::string_view movie(name, strnlen(name, 64));
                const bool part = std::ranges::any_of(Parts, [movie](std::string_view known)
                {
                    return SamePage(known, movie);
                });
                const bool listed = std::ranges::any_of(pages, [movie](const std::string& page)
                {
                    return SamePage(page, movie);
                });
                if (!movie.empty() && !part && !listed)
                {
                    pages.emplace_back(movie);
                }
            }
        }
        return pages;
    }
}
