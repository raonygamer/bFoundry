#include <blackout/i18n/GameLanguage.hpp>

#include <blackout/Runner.hpp>
#include <blackout/game/CodeSearch.hpp>
#include <blackout/game/CodeSite.hpp>

#include <blackout/GPointer.hpp>
#include <blackout/HookGroup.hpp>
#include <brunner/Disc.hpp>

#include <bjit/Memory.hpp>

#include <array>
#include <format>
#include <string>

namespace blackout::i18n
{
    namespace
    {
        // The game's languages, by the index it keeps of the one it plays in.
        struct GameLanguageFiles
        {
            std::string_view Tag;
            std::string_view Name;
            std::string_view Strings;
            std::string_view SpeechSuffix;
            std::uint32_t Index;
        };

        constexpr GameLanguageFiles Languages[] = {
            { "en-US", "English (US)", "Language/Strings/MainUS.bin", "EN", 1 },
            { "en-GB", "English (UK)", "Language/Strings/MainUK.bin", "EN", 0 },
            { "fr", "Français", "Language/Strings/MainFr.bin", "FR", 4 },
            { "de", "Deutsch", "Language/Strings/MainGe.bin", "GE", 3 },
            { "it", "Italiano", "Language/Strings/MainIt.bin", "IT", 6 },
            { "es", "Español", "Language/Strings/MainSp.bin", "SP", 5 },
        };

        // The missions whose levels have speech, by their level's number.
        constexpr std::array<std::uint32_t, 8> Missions = { 0, 1, 3, 4, 5, 6, 7, 8 };
        constexpr std::uint32_t LevelSlots = Missions.back() + 1;

        constexpr std::string_view MainText = "blackout-i18n/retail.main";

        // The index of the language the game plays in.
        constexpr game::Address CurrentLanguage = { 0x002D0D78 };
        // The speech files' suffixes, by the language's index: "EN", "FR" and so on.
        constexpr game::Address SpeechSuffixes = { 0x002AB3D4 };

        // As the game starts (0x1F8100, called at 0x20C27D), it sets English, mov dword
        // [0x2D0D78], 1, then goes on (jmp 0x1F8060), on either of two paths: the hooks are
        // on the jumps.
        constexpr game::CodeSite SetLanguage = { 0x001F8120, "C7 05 ? ? ? ? 01 00 00 00 E9" };
        constexpr game::CodeSite SetLanguageAgain = { 0x001F813B, "C7 05 ? ? ? ? 01 00 00 00 E9" };
        constexpr std::uint32_t SetLanguageLength = 10;
        // A mission's speech bank path, made from its suffix in ECX and its level in EDX:
        // movzx edx, byte [eax+0x2020C]; push ecx; push edx.
        constexpr game::CodeSite BankPath = { 0x00147B02, "0F B6 90 0C 02 02 00 51 52" };
        // Its speech streams' path, its level in EAX: movzx eax, byte [edx+0x2020C]; push
        // ecx; push eax.
        constexpr game::CodeSite StreamPath = { 0x0015426A, "0F B6 82 0C 02 02 00 51 50" };
        constexpr std::uint32_t LevelLength = 7;
        // Whether the mission plays speech, which the game does only in English, the
        // language in ECX: mov ecx, [0x2D0D78]; cmp ecx, ebx; je; cmp ecx, 1.
        constexpr game::CodeSite SpeechCheck = { 0x001407BB, "8B 0D ? ? ? ? 3B CB 74 09 83 F9 01" };
        constexpr std::uint32_t SpeechCheckLength = 6;
        constexpr std::uint32_t EnglishIndex = 1;

        std::string bankPath(std::uint32_t mission, const GameLanguageFiles& language)
        {
            return std::format("levels/level_{:02}/spch_{}", mission, language.SpeechSuffix);
        }

        std::string bankKey(std::uint32_t mission)
        {
            return std::format("blackout-i18n/retail.speech.{}", mission);
        }
    }

    bool GameLanguage::install(HookGroup& hooks)
    {
        constexpr std::array sites = { SetLanguage, SetLanguageAgain, BankPath, StreamPath, SpeechCheck };
        if (!m_Disc || !game::present(game::CodeSearch(*runner().Recompiler), "the game's language", sites))
        {
            return false;
        }
        for (const game::CodeSite& site : { SetLanguage, SetLanguageAgain })
        {
            hooks.hookInstruction(site.Address + SetLanguageLength, [this](bjit::InstructionContext&)
            {
                start();
            });
        }
        const auto suffix = [this](std::uint32_t mission)
        {
            return bjit::load<std::uint32_t>(SpeechSuffixes + 4 * speechIndex(mission));
        };
        hooks.hookInstruction(BankPath.Address + LevelLength, [suffix](bjit::InstructionContext& context)
        {
            context.registerValue(bjit::Register::ECX) = suffix(context.registerValue(bjit::Register::EDX));
        });
        hooks.hookInstruction(StreamPath.Address + LevelLength, [suffix](bjit::InstructionContext& context)
        {
            context.registerValue(bjit::Register::ECX) = suffix(context.registerValue(bjit::Register::EAX));
        });
        hooks.hookInstruction(SpeechCheck.Address + SpeechCheckLength, [this](bjit::InstructionContext& context)
        {
            // Speech in any language the strings are shown in.
            if (m_StartIndex.load(std::memory_order_relaxed) > static_cast<std::int32_t>(EnglishIndex))
            {
                context.registerValue(bjit::Register::ECX) = EnglishIndex;
            }
        });
        return true;
    }

    void GameLanguage::discover()
    {
        const GameLanguageFiles& american = Languages[0];
        const GameLanguageFiles& british = Languages[1];
        const bool britishText = !m_Disc->contains(american.Strings) && m_Disc->contains(british.Strings);
        for (const GameLanguageFiles& language : Languages)
        {
            const bool hasText = m_Disc->contains(language.Strings);
            // British English is only for discs without American strings.
            if (language.Index == british.Index && !hasText)
            {
                continue;
            }
            std::vector<std::string> keys;
            std::vector<std::string> paths;
            if (hasText)
            {
                keys.emplace_back(MainText);
                paths.emplace_back(language.Strings);
            }
            for (const std::uint32_t mission : Missions)
            {
                const std::string path = bankPath(mission, language);
                if (m_Disc->contains(path + ".bks") && m_Disc->contains(path + ".ssh"))
                {
                    keys.push_back(bankKey(mission));
                    paths.push_back(path);
                }
            }
            if (keys.empty())
            {
                continue;
            }
            std::vector<Catalog::Resource> resources;
            for (std::size_t index = 0; index < keys.size(); ++index)
            {
                resources.push_back({ keys[index], paths[index], index == 0 && hasText ? Domain::GameText : Domain::Speech });
            }
            const std::string_view fallback = britishText && language.Index == american.Index ? british.Tag : std::string_view();
            m_Catalog.language(m_Owner, { std::string(language.Tag), std::string(language.Name), std::string(fallback), 0 });
            m_Catalog.resources(m_Owner, language.Tag, resources, 0);
        }
        m_DefaultIndex.store(britishText ? british.Index : american.Index, std::memory_order_relaxed);
    }

    void GameLanguage::start()
    {
        std::call_once(m_Discovered, [this]
        {
            discover();
        });
        const std::uint32_t index = desiredIndex();
        bjit::store<std::uint32_t>(CurrentLanguage, index);
        m_StartIndex.store(static_cast<std::int32_t>(index), std::memory_order_relaxed);
    }

    std::uint32_t GameLanguage::desiredIndex() const
    {
        const std::string file = m_Catalog.resource({}, MainText, Domain::GameText);
        for (const GameLanguageFiles& language : Languages)
        {
            if (file == language.Strings)
            {
                return language.Index;
            }
        }
        return m_DefaultIndex.load(std::memory_order_relaxed);
    }

    std::uint32_t GameLanguage::speechIndex(std::uint32_t mission) const
    {
        if (mission >= LevelSlots)
        {
            return EnglishIndex;
        }

        struct Cached
        {
            std::uint64_t Revision = 0;
            std::uint32_t Index = EnglishIndex;
        };

        // The game asks for a bank as each mission loads, on its loading thread.
        thread_local std::array<Cached, LevelSlots> cache;
        Cached& entry = cache[mission];
        const std::uint64_t revision = m_Catalog.revision();
        if (revision != entry.Revision)
        {
            const std::string bank = m_Catalog.resource({}, bankKey(mission), Domain::Speech);
            entry = { revision, EnglishIndex };
            for (const GameLanguageFiles& language : Languages)
            {
                if (bank == bankPath(mission, language))
                {
                    entry.Index = language.Index;
                    break;
                }
            }
        }
        return entry.Index;
    }

    bool GameLanguage::pending() const
    {
        const std::int32_t started = m_StartIndex.load(std::memory_order_relaxed);
        return started >= 0 && static_cast<std::uint32_t>(started) != desiredIndex();
    }
}
