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

    // The language the player chooses: one of the catalog's, or the system's, "auto", which
    // the catalog follows as near as it has it. Kept in settings as "i18n"'s "language".
    class FOUNDRY_API LanguageSetting
    {
    public:
        // Reads the choice and has the catalog prefer it.
        LanguageSetting(Catalog& target, Settings& store, const GameLanguage* gameLanguage);

        // Chooses language, a tag the catalog has a language for, or "auto": false where it
        // has none.
        bool Select(const std::string& language);

        // The choice as the options show it: the language's name, or SYSTEM DEFAULT, with
        // (RESTART) while the game's own text waits for it to start again.
        std::string Describe() const;
        // The choice after this one, or before it, round the languages and SYSTEM DEFAULT.
        void Step(int direction);

    private:
        std::string GetChoice() const;

        Catalog& catalog;
        Settings& settings;
        const GameLanguage* game;
        mutable std::mutex mutex;
        std::string choice = "auto";
    };
}
