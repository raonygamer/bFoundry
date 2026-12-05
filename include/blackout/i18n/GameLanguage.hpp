#pragma once

#include <blackout/Export.hpp>

#include <blackout/i18n/Catalog.hpp>

#include <atomic>
#include <mutex>

namespace brunner
{
    class Disc;
}

namespace blackout
{
    class HookGroup;
}

namespace blackout::i18n
{
    // The game's own language: the strings file and the speech it plays in. The console's
    // language would choose them; the game sets English as it starts, and BLACK's discs
    // carry other languages' files besides. As the game starts, the languages whose files
    // the disc has join the catalog, as resources, and the game is set to the language shown
    // where the disc has its strings; the speech of each mission is the language shown's
    // where the disc has it, and the game plays it whatever its strings' language.
    class BLACKOUT_API GameLanguage
    {
    public:
        GameLanguage(Catalog& catalog, Catalog::Owner owner, const brunner::Disc* disc) noexcept :
            m_Catalog(catalog),
            m_Owner(owner),
            m_Disc(disc)
        {
        }

        // Places the hooks where the game's code is as they expect; false where it is not.
        bool install(HookGroup& hooks);

        // Whether the language shown differs from the strings the game started in, which it
        // changes only as it starts again.
        bool pending() const;

    private:
        // As the game sets its language.
        void start();
        void discover();
        // The game's index of the language whose strings are shown.
        std::uint32_t desiredIndex() const;
        // The game's index of the language whose speech mission plays.
        std::uint32_t speechIndex(std::uint32_t mission) const;

        Catalog& m_Catalog;
        Catalog::Owner m_Owner;
        const brunner::Disc* m_Disc;
        std::once_flag m_Discovered;
        std::atomic<std::uint32_t> m_DefaultIndex = 1;
        std::atomic<std::int32_t> m_StartIndex = -1;
    };
}
