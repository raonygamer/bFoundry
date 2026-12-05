#include "cinematics/IntroSkip.hpp"

#include "Runner.hpp"
#include "fixes/FrontEndLayout.hpp"
#include "game/CodeSearch.hpp"
#include "game/CodeSite.hpp"
#include "settings/Settings.hpp"

#include <blackout/HookGroup.hpp>
#include <blackout/Logger.hpp>

#include <array>
#include <cstring>
#include <string_view>

namespace blackout::cinematics
{
    namespace
    {
        namespace layout = fixes::layout;

        // The front end's update of its film player, with the front end in EBP: lea eax,
        // [ebp+0x4C]; call 0x209DC0; cmp dword [ebp+0x1F4], 0x37.
        constexpr game::CodeSite s_FilmUpdate{ 0x0020F0DE, "8D 45 4C E8 ? ? ? ? 83 BD F4 01 00 00 37" };
        // The film player's states from its film's start to its end.
        constexpr std::uint32_t s_FirstState = 2;
        constexpr std::uint32_t s_LastState = 0x1C;

        constexpr std::array<std::string_view, 2> s_Intros{ "LO_", "02_" };

        void skipIntro(bjit::InstructionContext& context)
        {
            auto* frontEnd = bjit::toPointer<layout::FrontEnd>(context.registerValue(bjit::Register::EBP));
            layout::FilmPlayer& player = frontEnd->Films;
            if (player.State < s_FirstState || player.State > s_LastState || frontEnd->Film >= layout::FilmCount)
            {
                return;
            }
            const auto* films = bjit::toPointer<const layout::FilmEntry>(layout::FilmTable);
            if (films[frontEnd->Film].Background)
            {
                return;
            }
            const std::string_view name(player.Name, strnlen(player.Name, sizeof(player.Name)));
            for (std::string_view intro : s_Intros)
            {
                if (name.starts_with(intro))
                {
                    if (!player.Skip)
                    {
                        Logger::info("skipped the film {}", name);
                    }
                    player.Skip = 1;
                    return;
                }
            }
        }
    }

    void skipIntros(HookGroup& hooks, Settings& settings)
    {
        if (!settings.flag("cinematics", "skip_intros", false))
        {
            return;
        }
        constexpr std::array sites{ s_FilmUpdate };
        if (game::present(game::CodeSearch(*runner().Recompiler), "skipping the intros", sites))
        {
            hooks.hookInstruction(s_FilmUpdate.Address, &skipIntro);
        }
    }
}
