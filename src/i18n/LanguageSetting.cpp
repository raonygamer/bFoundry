#include <foundry/i18n/LanguageSetting.hpp>

#include <foundry/i18n/Catalog.hpp>
#include <foundry/i18n/GameLanguage.hpp>
#include <foundry/platform/SystemLanguage.hpp>
#include <foundry/settings/Settings.hpp>

#include <algorithm>
#include <utility>

namespace foundry::i18n
{
    namespace
    {
        constexpr std::string_view Automatic = "auto"; ///< Persisted marker for following system language.

        /// Normalizes the platform's message language.
        ///
        /// @return Canonical tag or en-US when unavailable.
        std::string GetSystem()
        {
            const std::string tag = Message::Canonical(platform::GetSystemLanguage());
            return tag.empty() ? std::string("en-US") : tag;
        }

        /// Omits catalog records without content.
        ///
        /// @param catalog Registry to query.
        /// @return Selectable languages in catalog order.
        std::vector<LanguageInfo> Choices(const Catalog& catalog)
        {
            std::vector<LanguageInfo> languages = catalog.GetLanguages();
            std::erase_if(languages, [](const LanguageInfo& language)
            {
                return language.Domains == 0;
            });
            return languages;
        }
    }

    LanguageSetting::LanguageSetting(Catalog& target, Settings& store, const GameLanguage* gameLanguage) :
        catalog(target),
        settings(store),
        game(gameLanguage)
    {
        std::string chosen = settings.Text("i18n", "language", Automatic);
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
            chosen = Message::Canonical(chosen);
        }
        choice = chosen.empty() ? std::string(Automatic) : chosen;
        catalog.Prefer(choice == Automatic ? GetSystem() : choice);
    }

    std::string LanguageSetting::GetChoice() const
    {
        std::scoped_lock lock(mutex);
        return choice;
    }

    bool LanguageSetting::Select(const std::string& language)
    {
        const bool automatic = language == Automatic;
        const std::string tag = automatic ? GetSystem() : Message::Canonical(language);
        if (!automatic && std::ranges::none_of(Choices(catalog), [&tag](const LanguageInfo& info)
        {
            return info.ID == tag;
        }))
        {
            return false;
        }
        {
            std::scoped_lock lock(mutex);
            choice = automatic ? std::string(Automatic) : tag;
            settings.SetText("i18n", "language", choice);
        }
        catalog.Prefer(tag);
        settings.Save();
        return true;
    }

    std::string LanguageSetting::Describe() const
    {
        const std::vector<LanguageInfo> languages = Choices(catalog);
        const std::string chosen = GetChoice();
        const auto found = std::ranges::find(languages, chosen, &LanguageInfo::ID);
        std::string text = found == languages.end() ? "SYSTEM DEFAULT" : found->Name;
        if (game && game->IsPending())
        {
            text += " (RESTART)";
        }
        return text;
    }

    void LanguageSetting::Step(int direction)
    {
        const std::vector<LanguageInfo> languages = Choices(catalog);
        const std::string chosen = GetChoice();
        const auto found = std::ranges::find(languages, chosen, &LanguageInfo::ID);
        const int count = 1 + static_cast<int>(languages.size());
        int index = found == languages.end() ? 0 : 1 + static_cast<int>(found - languages.begin());
        index = (index + count + direction % count) % count;
        Select(index == 0 ? std::string(Automatic) : languages[static_cast<std::size_t>(index - 1)].ID);
    }
}
