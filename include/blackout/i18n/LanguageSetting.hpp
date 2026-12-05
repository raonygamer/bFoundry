#pragma once

#include <blackout/Export.hpp>

#include <mutex>
#include <string>

namespace blackout
{
    class Settings;
}

namespace blackout::i18n
{
    class Catalog;
    class GameLanguage;

    // The language the player chooses: one of the catalog's, or the system's, "auto", which
    // the catalog follows as near as it has it. Kept in settings as "i18n"'s "language".
    class BLACKOUT_API LanguageSetting
    {
    public:
        // Reads the choice and has the catalog prefer it.
        LanguageSetting(Catalog& catalog, Settings& settings, const GameLanguage* game);

        // Chooses language, a tag the catalog has a language for, or "auto": false where it
        // has none.
        bool select(const std::string& language);

        // The choice as the options show it: the language's name, or SYSTEM DEFAULT, with
        // (RESTART) while the game's own text waits for it to start again.
        std::string describe() const;
        // The choice after this one, or before it, round the languages and SYSTEM DEFAULT.
        void step(int direction);

    private:
        std::string choice() const;

        Catalog& m_Catalog;
        Settings& m_Settings;
        const GameLanguage* m_Game;
        mutable std::mutex m_Mutex;
        std::string m_Choice = "auto";
    };
}
