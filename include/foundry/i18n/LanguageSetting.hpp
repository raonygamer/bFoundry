#pragma once

#include <foundry/Export.hpp>

#include <mutex>
#include <string>

namespace foundry
{
    class Settings;
}

namespace foundry::i18n
{
    class Catalog;
    class GameLanguage;

    /// The language the player chooses: one of the catalog's, or the system's, "auto", which the catalog follows
    /// as near as it has it. Kept in settings as "i18n"'s "language".
    class FOUNDRY_API LanguageSetting
    {
    public:
        /// Loads the saved choice, migrating legacy tags, and updates the catalog.
        ///
        /// @param target Catalog to follow the preference.
        /// @param store Runtime settings retained for saving selections.
        /// @param gameLanguage Optional borrowed service reporting pending game text changes.
        LanguageSetting(Catalog& target, Settings& store, const GameLanguage* gameLanguage);

        /// Applies and saves a supported language or the system default.
        ///
        /// @param language Language tag or `auto`.
        /// @return False if an explicit tag has no available catalog content.
        bool Select(const std::string& language);

        /// Formats the selection for the options menu.
        ///
        /// @return Language name or SYSTEM DEFAULT with a restart hint when game text must change.
        std::string Describe() const;
        /// Cycles through the available languages and system default, saving the result.
        ///
        /// @param direction Signed number of choices to advance.
        void Step(int direction);

    private:
        /// Reads the saved preference under the lock.
        ///
        /// @return Explicit tag or `auto`, before fallback.
        std::string GetChoice() const;

        Catalog& catalog;            ///< Registry of available language data.
        Settings& settings;          ///< Document storing the i18n language preference.
        const GameLanguage* game;    ///< Optional source of game restart status.
        mutable std::mutex mutex;    ///< Protects changes to the selected preference.
        std::string choice = "auto"; ///< Canonical tag or automatic selection marker.
    };
}
