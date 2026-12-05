#include <blackout/i18n/LanguageSetting.hpp>

#include <blackout/i18n/Catalog.hpp>
#include <blackout/i18n/GameLanguage.hpp>
#include <blackout/platform/SystemLanguage.hpp>
#include <blackout/settings/Settings.hpp>

#include <algorithm>
#include <utility>

namespace blackout::i18n
{
    namespace
    {
        constexpr std::string_view Automatic = "auto";

        std::string system()
        {
            const std::string tag = Message::canonical(platform::systemLanguage());
            return tag.empty() ? std::string("en-US") : tag;
        }

        // The languages a choice may be: those with anything to show.
        std::vector<LanguageInfo> choices(const Catalog& catalog)
        {
            std::vector<LanguageInfo> languages = catalog.languages();
            std::erase_if(languages, [](const LanguageInfo& language)
            {
                return language.Domains == 0;
            });
            return languages;
        }
    }

    LanguageSetting::LanguageSetting(Catalog& catalog, Settings& settings, const GameLanguage* game) :
        m_Catalog(catalog),
        m_Settings(settings),
        m_Game(game)
    {
        std::string chosen = m_Settings.text("i18n", "language", Automatic);
        // The console's names, as earlier versions kept them.
        constexpr std::pair<std::string_view, std::string_view> Renamed[] = { { "fra", "fr" }, { "int", "en-US" }, { "deu", "de" }, { "esp", "es" }, { "ita", "it" } };
        for (const auto& [before, now] : Renamed)
        {
            if (chosen == before)
            {
                chosen = now;
            }
        }
        if (chosen != Automatic)
        {
            chosen = Message::canonical(chosen);
        }
        m_Choice = chosen.empty() ? std::string(Automatic) : chosen;
        m_Catalog.prefer(m_Choice == Automatic ? system() : m_Choice);
    }

    std::string LanguageSetting::choice() const
    {
        std::scoped_lock lock(m_Mutex);
        return m_Choice;
    }

    bool LanguageSetting::select(const std::string& language)
    {
        const bool automatic = language == Automatic;
        const std::string tag = automatic ? system() : Message::canonical(language);
        if (!automatic && std::ranges::none_of(choices(m_Catalog), [&tag](const LanguageInfo& info)
        {
            return info.ID == tag;
        }))
        {
            return false;
        }
        {
            std::scoped_lock lock(m_Mutex);
            m_Choice = automatic ? std::string(Automatic) : tag;
            m_Settings.setText("i18n", "language", m_Choice);
        }
        m_Catalog.prefer(tag);
        m_Settings.save();
        return true;
    }

    std::string LanguageSetting::describe() const
    {
        const std::vector<LanguageInfo> languages = choices(m_Catalog);
        const std::string chosen = choice();
        const auto found = std::ranges::find(languages, chosen, &LanguageInfo::ID);
        std::string text = found == languages.end() ? "SYSTEM DEFAULT" : found->Name;
        if (m_Game && m_Game->pending())
        {
            text += " (RESTART)";
        }
        return text;
    }

    void LanguageSetting::step(int direction)
    {
        const std::vector<LanguageInfo> languages = choices(m_Catalog);
        const std::string chosen = choice();
        const auto found = std::ranges::find(languages, chosen, &LanguageInfo::ID);
        const int count = 1 + static_cast<int>(languages.size());
        int index = found == languages.end() ? 0 : 1 + static_cast<int>(found - languages.begin());
        index = (index + count + direction % count) % count;
        select(index == 0 ? std::string(Automatic) : languages[static_cast<std::size_t>(index - 1)].ID);
    }
}
