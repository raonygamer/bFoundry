#pragma once

#include <foundry/Export.hpp>

#include <foundry/i18n/Catalog.hpp>

#include <atomic>
#include <mutex>

namespace runner
{
    class Disc;
}

namespace foundry
{
    class HookGroup;
}

namespace foundry::i18n
{
    // The game's own language: the strings file and the speech it plays in. The console's
    // language would choose them; the game sets English as it starts, and BLACK's discs
    // carry other languages' files besides. As the game starts, the languages whose files
    // the disc has join the catalog, as resources, and the game is set to the language shown
    // where the disc has its strings; the speech of each mission is the language shown's
    // where the disc has it, and the game plays it whatever its strings' language.
    class FOUNDRY_API GameLanguage
    {
    public:
        GameLanguage(Catalog& target, Catalog::Owner giver, const runner::Disc* gameDisc) noexcept :
            catalog(target),
            owner(giver),
            disc(gameDisc)
        {
        }

        // Places the hooks where the game's code is as they expect; false where it is not.
        bool Install(HookGroup& hooks);

        // Whether the language shown differs from the strings the game started in, which it
        // changes only as it starts again.
        bool IsPending() const;

    private:
        // As the game sets its language.
        void Start();
        void Discover();
        // The game's index of the language whose strings are shown.
        std::uint32_t GetDesiredIndex() const;
        // The game's index of the language whose speech mission plays.
        std::uint32_t SpeechIndex(std::uint32_t mission) const;

        Catalog& catalog;
        Catalog::Owner owner;
        const runner::Disc* disc;
        std::once_flag discovered;
        std::atomic<std::uint32_t> defaultIndex = 1;
        std::atomic<std::int32_t> startIndex = -1;
    };
}
