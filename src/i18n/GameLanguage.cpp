#include <foundry/i18n/GameLanguage.hpp>

#include <foundry/black/Black.hpp>

#include <foundry/Runner.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <foundry/GPointer.hpp>
#include <foundry/HookGroup.hpp>
#include <runner/Disc.hpp>

#include <bjit/guest/Memory.hpp>

#include <array>
#include <format>
#include <string>

namespace foundry::i18n
{
    namespace
    {
        /// The game's languages, by the index it keeps of the one it plays in.
        struct GameLanguageFiles
        {
            std::string_view Tag;          ///< Catalog language tag.
            std::string_view Name;         ///< Native display name for the options menu.
            std::string_view Strings;      ///< Main text table relative to the disc root.
            std::string_view SpeechSuffix; ///< Two-letter code in the mission speech filenames.
            std::uint32_t Index;           ///< Value used in the game's language and suffix tables.
        };

        /// Maps the retail string filenames and speech suffixes to BLACK's language indices.
        constexpr GameLanguageFiles Languages[] = {
            { "en-US", "English (US)", "Language/Strings/MainUS.bin", "EN", 1 },
            { "en-GB", "English (UK)", "Language/Strings/MainUK.bin", "EN", 0 },
            { "fr", "Français", "Language/Strings/MainFr.bin", "FR", 4 },
            { "de", "Deutsch", "Language/Strings/MainGe.bin", "GE", 3 },
            { "it", "Italiano", "Language/Strings/MainIt.bin", "IT", 6 },
            { "es", "Español", "Language/Strings/MainSp.bin", "SP", 5 },
        };

        /// The missions whose levels have speech, by their level's number.
        constexpr std::array<std::uint32_t, 8> Missions = { 0, 1, 3, 4, 5, 6, 7, 8 };
        /// Size of the per-thread speech cache including gaps in level numbering.
        constexpr std::uint32_t LevelSlots = Missions.back() + 1;

        /// Shared resource key for the retail main string table.
        constexpr std::string_view MainText = "foundry-i18n/retail.main";

        /// First startup path selecting English.
        ///
        /// @note At 0x1F8100, called from 0x20C27D, both paths execute `mov dword [0x2D0D78], 1` then jump to
        ///       0x1F8060. The hooks intercept the jumps.
        constexpr game::CodeSite SetLanguage = { 0x001F8120, "C7 05 ? ? ? ? 01 00 00 00 E9" };
        /// Second English store followed by the same startup jump as SetLanguage.
        constexpr game::CodeSite SetLanguageAgain = { 0x001F813B, "C7 05 ? ? ? ? 01 00 00 00 E9" };
        constexpr std::uint32_t SetLanguageLength = 10; ///< Bytes from the language store to the intercepted jump.
        /// Mission bank filename arguments.
        ///
        /// @note At 0x147B02 BLACK loads the level with `movzx edx, byte [eax+0x2020C]` and pushes ECX (suffix)
        ///       then EDX.
        constexpr game::CodeSite BankPath = { 0x00147B02, "0F B6 90 0C 02 02 00 51 52" };
        /// Mission speech stream filename arguments.
        ///
        /// @note At 0x15426A BLACK loads the level with `movzx eax, byte [edx+0x2020C]` and pushes ECX then EAX.
        constexpr game::CodeSite StreamPath = { 0x0015426A, "0F B6 82 0C 02 02 00 51 50" };
        constexpr std::uint32_t LevelLength = 7; ///< Bytes to skip the level load before substituting the suffix.
        /// English-only mission speech gate.
        ///
        /// @note At 0x1407BB BLACK executes `mov ecx, [0x2D0D78]`, compares ECX with EBX, jumps on equality and
        ///       otherwise compares ECX with 1.
        constexpr game::CodeSite SpeechCheck = { 0x001407BB, "8B 0D ? ? ? ? 3B CB 74 09 83 F9 01" };
        constexpr std::uint32_t SpeechCheckLength = 6; ///< Bytes to skip the language load before overriding ECX.
        constexpr std::uint32_t EnglishIndex = 1;      ///< English selector accepted by the game's speech gate.

        /// Builds the shared disc filename stem for mission speech.
        ///
        /// @param mission Level number.
        /// @param language Language supplying the suffix.
        /// @return Path before the .bks and .ssh extensions.
        std::string GetBankPath(std::uint32_t mission, const GameLanguageFiles& language)
        {
            return std::format("levels/level_{:02}/spch_{}", mission, language.SpeechSuffix);
        }

        /// Identifies the catalog resource for one mission.
        ///
        /// @param mission Level number.
        /// @return Qualified speech key shared by all languages.
        std::string BankKey(std::uint32_t mission)
        {
            return std::format("foundry-i18n/retail.speech.{}", mission);
        }
    }

    bool GameLanguage::Install(HookGroup& hooks)
    {
        constexpr std::array Sites = { SetLanguage, SetLanguageAgain, BankPath, StreamPath, SpeechCheck };
        if (!disc || !game::Present(game::CodeSearch(*GetRunner().Machine), "the game's language", Sites))
        {
            return false;
        }
        for (const game::CodeSite& site : { SetLanguage, SetLanguageAgain })
        {
            hooks.HookInstruction(site.Address + SetLanguageLength, [this](bjit::hook::InstructionContext&)
            {
                Start();
            });
        }
        const auto suffix = [this](std::uint32_t mission)
        {
            return black::Language::SpeechSuffixes[SpeechIndex(mission)];
        };
        hooks.HookInstruction(BankPath.Address + LevelLength, [suffix](bjit::hook::InstructionContext& context)
        {
            context.GetRegister(bjit::guest::Register::ECX) = suffix(context.GetRegister(bjit::guest::Register::EDX));
        });
        hooks.HookInstruction(StreamPath.Address + LevelLength, [suffix](bjit::hook::InstructionContext& context)
        {
            context.GetRegister(bjit::guest::Register::ECX) = suffix(context.GetRegister(bjit::guest::Register::EAX));
        });
        hooks.HookInstruction(SpeechCheck.Address + SpeechCheckLength, [this](bjit::hook::InstructionContext& context)
        {
            // Speech in any language the strings are shown in.
            if (startIndex.load(std::memory_order_relaxed) > static_cast<std::int32_t>(EnglishIndex))
            {
                context.GetRegister(bjit::guest::Register::ECX) = EnglishIndex;
            }
        });
        return true;
    }

    void GameLanguage::Discover()
    {
        const GameLanguageFiles& american = Languages[0];
        const GameLanguageFiles& british = Languages[1];
        const bool britishText = !disc->Contains(american.Strings) && disc->Contains(british.Strings);
        for (const GameLanguageFiles& language : Languages)
        {
            const bool hasText = disc->Contains(language.Strings);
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
                const std::string path = GetBankPath(mission, language);
                if (disc->Contains(path + ".bks") && disc->Contains(path + ".ssh"))
                {
                    keys.push_back(BankKey(mission));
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
            catalog.AddLanguage(owner, { std::string(language.Tag), std::string(language.Name), std::string(fallback), 0 });
            catalog.Resources(owner, language.Tag, resources, 0);
        }
        defaultIndex.store(britishText ? british.Index : american.Index, std::memory_order_relaxed);
    }

    void GameLanguage::Start()
    {
        std::call_once(discovered, [this]
        {
            Discover();
        });
        const std::uint32_t index = GetDesiredIndex();
        *black::Language::Current = index;
        startIndex.store(static_cast<std::int32_t>(index), std::memory_order_relaxed);
    }

    std::uint32_t GameLanguage::GetDesiredIndex() const
    {
        const std::string file = catalog.GetResourcePath({}, MainText, Domain::GameText);
        for (const GameLanguageFiles& language : Languages)
        {
            if (file == language.Strings)
            {
                return language.Index;
            }
        }
        return defaultIndex.load(std::memory_order_relaxed);
    }

    std::uint32_t GameLanguage::SpeechIndex(std::uint32_t mission) const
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
        thread_local std::array<Cached, LevelSlots> Cache;
        Cached& entry = Cache[mission];
        const std::uint64_t revision = catalog.GetRevision();
        if (revision != entry.Revision)
        {
            const std::string bank = catalog.GetResourcePath({}, BankKey(mission), Domain::Speech);
            entry = { revision, EnglishIndex };
            for (const GameLanguageFiles& language : Languages)
            {
                if (bank == GetBankPath(mission, language))
                {
                    entry.Index = language.Index;
                    break;
                }
            }
        }
        return entry.Index;
    }

    bool GameLanguage::IsPending() const
    {
        const std::int32_t started = startIndex.load(std::memory_order_relaxed);
        return started >= 0 && static_cast<std::uint32_t>(started) != GetDesiredIndex();
    }
}
