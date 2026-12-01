#include "GameLanguage.hpp"
#include "../catalog/Catalog.hpp"
#include "cpu/x86_context.h"
#include "game/layouts/GameState.hpp"
#include <array>
#include <atomic>
#include <blackout/DiscFiles.hpp>
#include <blackout/GPointer.hpp>
#include <blackout/GuestProbe.hpp>
#include <blackout/ServiceRef.hpp>
#include <cstdio>

namespace i18n
{
    namespace
    {
        struct RetailLanguage
        {
            const char *Tag, *Name, *Strings, *SpeechSuffix;
            unsigned Index;
            static constexpr blackout::GPointer<unsigned> Current{ 0x2D0D78 };
        };
        constexpr RetailLanguage s_Retail[]{
            { "en-US", "English (US)", "Language/Strings/MainUS.bin", "EN", 1 },
            { "en-GB", "English (UK)", "Language/Strings/MainUK.bin", "EN", 0 },
            { "fr", "Français", "Language/Strings/MainFr.bin", "FR", 4 },
            { "de", "Deutsch", "Language/Strings/MainGe.bin", "GE", 3 },
            { "it", "Italiano", "Language/Strings/MainIt.bin", "IT", 6 },
            { "es", "Español", "Language/Strings/MainSp.bin", "SP", 5 }
        };
        const blackout::ModAPI* s_API{};
        blackout::LocalizationOwner s_Owner{};
        std::atomic<int> s_BootIndex{ -1 };
        std::atomic<unsigned> s_DefaultIndex{ 1 };
        constexpr std::array<unsigned, 8> s_Missions{ 0, 1, 3, 4, 5, 6, 7, 8 };
        constexpr unsigned s_LevelSlots = s_Missions.back() + 1;
        struct SpeechBank
        {
            std::string Key, Path;
            SpeechBank() = default;
            SpeechBank(unsigned mission, const RetailLanguage& language)
            {
                char directory[48];
                std::snprintf(directory, sizeof(directory), "levels/level_%02u/spch_%s", mission, language.SpeechSuffix);
                Path = directory;
                Key = "blackout-i18n/retail.speech." + std::to_string(mission);
            }
        };
        unsigned SpeechIndex()
        {
            auto game = *retail::Game::Current;
            if (!game || game->Level >= s_LevelSlots)
                return 1;
            struct CachedSelection
            {
                std::uint64_t Revision{};
                unsigned Index = 1;
            };
            static thread_local std::array<CachedSelection, s_LevelSlots> cache;
            auto& entry = cache[game->Level];
            const auto& catalog = Catalog::instance();
            const auto revision = catalog.revision();
            if (revision != entry.Revision)
            {
                const SpeechBank fallback(game->Level, s_Retail[0]);
                const auto bank = catalog.resource(nullptr, fallback.Key.c_str(), blackout::LocalizationDomain::Speech);
                entry = { revision, 1 };
                for (const auto& language : s_Retail)
                    if (bank == SpeechBank(game->Level, language).Path)
                    {
                        entry.Index = language.Index;
                        break;
                    }
            }
            return entry.Index;
        }
        constexpr char s_MainText[] = "blackout-i18n/retail.main";
        unsigned DesiredIndex()
        {
            auto file = Catalog::instance().resource(nullptr, s_MainText, blackout::LocalizationDomain::GameText);
            for (const auto& candidate : s_Retail)
                if (file == candidate.Strings)
                    return candidate.Index;
            return s_DefaultIndex;
        }
        bool Boot(X86Context&)
        {
            blackout::ServiceRef<blackout::DiscFiles> disc(*s_API, blackout::DiscFilesService);
            if (!disc)
                return true;
            static std::once_flag discovered;
            std::call_once(discovered, [&]
            {
                auto& catalog = Catalog::instance();
                for (const auto& l : s_Retail)
                {
                    const bool hasText = disc->contains(l.Strings);
                    if (l.Index == 0 && !hasText)
                        continue;
                    std::array<SpeechBank, s_LevelSlots> banks{};
                    std::vector<blackout::LanguageResource> resources;
                    if (hasText)
                        resources.push_back({ s_MainText, l.Strings, blackout::LocalizationDomain::GameText });
                    for (unsigned mission : s_Missions)
                    {
                        auto& bank = banks[mission];
                        bank = SpeechBank(mission, l);
                        if (disc->contains((bank.Path + ".bks").c_str()) && disc->contains((bank.Path + ".ssh").c_str()))
                            resources.push_back({ bank.Key.c_str(), bank.Path.c_str(), blackout::LocalizationDomain::Speech });
                    }
                    if (resources.empty())
                        continue;
                    catalog.language(s_Owner, { l.Tag, l.Name, nullptr, 0 });
                    catalog.resources(s_Owner, l.Tag, resources, 0);
                }
                s_DefaultIndex = !disc->contains(s_Retail[0].Strings) && disc->contains(s_Retail[1].Strings) ? 0 : 1;
            });
            const auto index = DesiredIndex();
            *RetailLanguage::Current = index;
            s_BootIndex.store(static_cast<int>(index));
            return true;
        }
    }
    bool GameLanguage::publish(const blackout::ModAPI& api, blackout::LocalizationOwner owner)
    {
        if (!blackout::BindGuestMemory(api))
            return false;
        s_API = &api;
        s_Owner = owner;
        static constexpr blackout::GuestProbe boot{ Boot }, speech{ [](X86Context& cpu)
        {
            if (s_BootIndex.load() > 1)
                cpu.ecx = 1;
            return true;
        } };
        static constexpr blackout::GuestProbe filenames{ [](X86Context& cpu)
        {
            cpu.edx = SpeechIndex();
            return true;
        } };
        static constexpr blackout::GuestProbe streams{ [](X86Context& cpu)
        {
            cpu.eax = SpeechIndex();
            return true;
        } };
        return boot.publish(api, "GameLanguage") && speech.publish(api, "SpeechLanguageGate") &&
               filenames.publish(api, "SpeechBankLanguage") && streams.publish(api, "SpeechStreamLanguage");
    }
    bool GameLanguage::pending()
    {
        const int current = s_BootIndex.load();
        return current >= 0 && static_cast<unsigned>(current) != DesiredIndex();
    }
}
