#include "Selection.hpp"
#include "../catalog/Catalog.hpp"
#include "../catalog/Message.hpp"
#include "../game/GameLanguage.hpp"
#include <algorithm>
#include <blackout/OptionsEntry.hpp>
#include <blackout/PreferenceStrings.hpp>
#include <blackout/Preferences.hpp>
#include <blackout/ServiceDirectory.hpp>
#include <blackout/ServiceRef.hpp>
#include <blackout/SettingValues.hpp>
#include <blackout/SharedOptions.hpp>
#include <cstdio>
#include <windows.h>

namespace localization
{
    const blackout::ModAPI* Selection::s_API{};
    std::string Selection::s_Preference;
    std::mutex Selection::s_Mutex;
    std::atomic<std::uint64_t> Selection::s_Notified{};

    std::string Selection::system()
    {
        wchar_t locale[LOCALE_NAME_MAX_LENGTH]{};
        if (!LCIDToLocaleName(MAKELCID(GetUserDefaultUILanguage(), SORT_DEFAULT), locale, LOCALE_NAME_MAX_LENGTH, 0))
            return "en-US";
        char tag[LOCALE_NAME_MAX_LENGTH]{};
        if (!WideCharToMultiByte(CP_UTF8, 0, locale, -1, tag, sizeof(tag), nullptr, nullptr))
            return "en-US";
        return Message::canonical(tag);
    }

    bool Selection::select(const char* id)
    {
        if (!id || !s_API)
            return false;
        const bool automatic = std::string_view(id) == "auto";
        const auto tag = automatic ? system() : Message::canonical(id);
        auto& catalog = Catalog::instance();
        if (!automatic && std::ranges::none_of(catalog.languages(), [&](const auto& l)
        {
            return l.ID == tag && l.Domains;
        }))
            return false;
        {
            std::lock_guard lock(s_Mutex);
            s_Preference = automatic ? "auto" : tag;
            catalog.prefer(tag);
            if (blackout::ServiceRef<blackout::PreferenceStrings> prefs(*s_API, blackout::PreferenceStringsService); prefs)
                prefs->write("language", s_Preference.c_str());
        }
        if (blackout::ServiceRef<blackout::PreferenceFile> prefs(*s_API, blackout::PreferenceFileService); prefs)
            prefs->save();
        notify();
        return true;
    }

    void Selection::notify()
    {
        if (!s_API)
            return;
        auto& catalog = Catalog::instance();
        auto revision = catalog.revision();
        if (revision == s_Notified.load())
            return;
        std::string active;
        {
            std::lock_guard lock(s_Mutex);
            revision = catalog.revision();
            if (revision == s_Notified)
                return;
            s_Notified = revision;
            active = catalog.active();
        }
        blackout::ServiceRef<blackout::ServiceDirectory> directory(*s_API, blackout::ServiceDirectoryService);
        if (directory)
            directory->visit(blackout::LanguageObserver::Prefix, &active, [](void* data, const char* name)
            {
                if (blackout::ServiceRef<blackout::LanguageObserver> observer(*s_API, name); observer && observer->Changed)
                    observer->changed(static_cast<std::string*>(data)->c_str());
            });
    }

    bool Selection::publish(const blackout::ModAPI& api)
    {
        blackout::ServiceRef<blackout::PreferenceStrings> prefs(api, blackout::PreferenceStringsService);
        if (!prefs)
            return false;
        s_API = &api;
        char raw[96]{};
        prefs->read("language", raw);
        s_Preference = *raw ? raw : "auto";
        constexpr std::pair<const char*, const char*> legacy[]{ { "fra", "fr" }, { "int", "en-US" }, { "deu", "de" }, { "esp", "es" }, { "ita", "it" } };
        for (auto [old, current] : legacy)
            if (s_Preference == old)
                s_Preference = current;
        if (s_Preference != "auto")
        {
            s_Preference = Message::canonical(s_Preference.c_str());
            if (s_Preference.empty())
                s_Preference = "auto";
        }
        Catalog::instance().prefer(s_Preference == "auto" ? system() : s_Preference);
        static constexpr char s_Provider[] = "i18n.settings.language.1";
        static constexpr blackout::MenuItem s_Item[]{ { 0, 3, 71, "GENERAL", "blackout-i18n/language", blackout::ControlKind::Value, 0, s_Provider } };
        static constexpr blackout::SharedOptions s_General{ "general", "GENERAL", blackout::FirstOptionOrder, s_Item, 1 };
        static constexpr blackout::SettingValues s_Choices{ [](int, int step, char* text, std::size_t size)
        {
            auto languages = Catalog::instance().languages();
            std::erase_if(languages, [](const auto& info)
            {
                return !info.Domains;
            });
            std::string pref;
            {
                std::lock_guard lock(s_Mutex);
                pref = s_Preference;
            }
            auto chosen = std::ranges::find(languages, pref, &LanguageInfo::ID);
            int index = chosen == languages.end() ? 0 : 1 + static_cast<int>(chosen - languages.begin());
            int count = 1 + static_cast<int>(languages.size());
            if (step)
            {
                index = (index + count + step % count) % count;
                select(index ? languages[index - 1].ID.c_str() : "auto");
            }
            auto name = index ? languages[index - 1].Name.c_str() : "SYSTEM DEFAULT";
            std::snprintf(text, size, "%s%s", name, GameLanguage::pending() ? " (RESTART)" : "");
        }, []
        {
            select("auto");
        } };
        return api.publishService(s_Provider, &s_Choices) && s_General.publish(api, "blackout-i18n");
    }
}
