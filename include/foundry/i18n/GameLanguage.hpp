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
    /// Selects BLACK's string table at startup and speech independently for each mission.
    ///
    /// @note The console language would normally select both. BLACK sets English on both startup paths at
    ///       0x1F8120 and 0x1F813B, even on discs containing other language files.
    class FOUNDRY_API GameLanguage
    {
    public:
        /// Connects disc discovery to the catalog.
        ///
        /// @param target Catalog that outlives the hooks.
        /// @param giver Registration receiving game language resources.
        /// @param gameDisc Borrowed game disc, or null to disable discovery.
        GameLanguage(Catalog& target, Catalog::Owner giver, const runner::Disc* gameDisc) noexcept :
            catalog(target),
            owner(giver),
            disc(gameDisc)
        {
        }

        /// Hooks string selection and both speech paths.
        ///
        /// @param hooks Registrations removed before the language service is destroyed.
        /// @return False without a disc or a match at every required instruction site.
        bool Install(HookGroup& hooks);

        /// Checks whether the game must restart to change its string table.
        ///
        /// @return True after startup when the desired strings differ from those selected.
        bool IsPending() const;

    private:
        /// Discovers languages once and overrides the game's initial English selection.
        void Start();
        /// Registers the string files and paired speech banks found on this disc.
        void Discover();
        /// Matches the active text resource to BLACK's table.
        ///
        /// @return The matching language index or this disc's English default.
        std::uint32_t GetDesiredIndex() const;
        /// Resolves speech for a level using a per-thread cache keyed by catalog revision.
        ///
        /// @param mission Level number used in the speech paths.
        /// @return Game language index, falling back to English for missing or out-of-range missions.
        std::uint32_t SpeechIndex(std::uint32_t mission) const;

        Catalog& catalog;          ///< Shared registry of available languages and resources.
        Catalog::Owner owner;      ///< Registration to which disc resources belong.
        const runner::Disc* disc;  ///< Optional borrowed source of the game's language files.
        std::once_flag discovered; ///< Ensures that repeated startup paths scan the disc only once.
        /// English text index, preferring UK when only its table is present.
        std::atomic<std::uint32_t> defaultIndex = 1;
        std::atomic<std::int32_t> startIndex = -1; ///< Initial string table selection, negative before the game sets it.
    };
}
