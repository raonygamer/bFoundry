#include <foundry/black/FrontEnd.hpp>

#include <algorithm>

namespace black
{
    namespace
    {
        /// Shared assets, audio and overlays excluded from the list of movies the front end can open as pages.
        constexpr std::array<std::string_view, 14> Parts = { "empty", "core", "corexbox", "common", "commonxbox", "feaudio", "paudio", "loading_screen", "loadoverlayblack", "loadoverlayhard", "loadoverlayeasy", "controllerdisconnected", "hitring", "sniperhud" };

        /// Resolves the sound exports shared by the title and pause movies.
        ///
        /// @param sound Cue requested by the menu.
        /// @return The PAudio.awd number, or zero for cues exclusive to the title.
        /// @note InGameOn.bin's PAudio movie exports SNDSelect, SNDOpen, SNDError, SNDChange, SNDClose
        ///       and SNDBack in this order. SNDOpen uses p_confirm.wav.
        constexpr std::uint32_t PauseNumber(FrontEnd::Sound sound) noexcept
        {
            using enum FrontEnd::Sound;
            switch (sound)
            {
            case Proceed:
                return 1;
            case Expand:
                return 2;
            case Cancel:
                return 3;
            case Scroll:
                return 4;
            case Collapse:
                return 5;
            case Back:
                return 6;
            default:
                return 0;
            }
        }
    }

    void FrontEnd::PlayCue(Sound sound)
    {
        const auto* system = SoundSystem::Get();
        if (!PlaySound || !system || !system->IsPlayable())
        {
            return;
        }
        const auto number = system->Output->Player->Paired ? static_cast<std::uint32_t>(sound) : PauseNumber(sound);
        if (number)
        {
            PlaySound(number);
        }
    }

    void FrontEnd::RegisterMenuSounds()
    {
        const auto* system = SoundSystem::Get();
        if (!LoadSound || !SoundNames || !system || !system->IsPlayable())
        {
            return;
        }
        constexpr std::size_t PauseScrollName = 0;
        constexpr std::size_t ScrollName = 1;
        constexpr std::size_t MapName = 2;
        if (system->Output->Player->Paired)
        {
            LoadSound(0, static_cast<std::uint32_t>(Sound::Scroll), SoundNames[ScrollName]);
            LoadSound(0, static_cast<std::uint32_t>(Sound::Map), SoundNames[MapName]);
        }
        else
        {
            LoadSound(0, PauseNumber(Sound::Scroll), SoundNames[PauseScrollName]);
        }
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
