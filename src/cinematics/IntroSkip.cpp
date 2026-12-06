#include <blackout/cinematics/IntroSkip.hpp>

#include <blackout/Runner.hpp>
#include <blackout/fixes/FrontEndLayout.hpp>
#include <blackout/game/CodeSearch.hpp>
#include <blackout/game/CodeSite.hpp>

#include <blackout/HookGroup.hpp>
#include <blackout/Logger.hpp>

#include <array>
#include <atomic>
#include <cstring>
#include <string_view>

namespace blackout::cinematics
{
    namespace
    {
        namespace layout = fixes::layout;

        // The front end's update of its film player, with the front end in EBP: lea eax,
        // [ebp+0x4C]; call 0x209DC0; cmp dword [ebp+0x1F4], 0x37.
        constexpr game::CodeSite FilmUpdate = { 0x0020F0DE, "8D 45 4C E8 ? ? ? ? 83 BD F4 01 00 00 37" };
        // The film player's states from its film's start to its end.
        constexpr std::uint32_t FirstState = 2;
        constexpr std::uint32_t LastState = 0x1C;

        constexpr std::array<std::string_view, 2> Intros = { "LO_", "02_" };

        std::atomic<bool> s_Skipping = false;

        void skipIntro(bjit::InstructionContext& context)
        {
            if (!s_Skipping.load(std::memory_order_relaxed))
            {
                return;
            }
            auto* frontEnd = bjit::toPointer<layout::FrontEnd>(context.registerValue(bjit::Register::EBP));
            layout::FilmPlayer& player = frontEnd->Films;
            if (player.State < FirstState || player.State > LastState || frontEnd->Film >= layout::FilmCount)
            {
                return;
            }
            const auto* films = bjit::toPointer<const layout::FilmEntry>(layout::FilmTable);
            if (films[frontEnd->Film].Background)
            {
                return;
            }
            const std::string_view name(player.Name, strnlen(player.Name, sizeof(player.Name)));
            for (std::string_view intro : Intros)
            {
                if (name.starts_with(intro))
                {
                    if (!player.Skip)
                    {
                        Logger::info("cinematics: skipped {}", name);
                    }
                    player.Skip = 1;
                    return;
                }
            }
        }
    }

    bool skipIntros(HookGroup& hooks)
    {
        constexpr std::array sites = { FilmUpdate };
        if (!game::present(game::CodeSearch(*runner().Recompiler), "skipping the intros", sites))
        {
            return false;
        }
        hooks.hookInstruction(FilmUpdate.Address, &skipIntro);
        return true;
    }

    void setSkipIntros(bool skipping) noexcept
    {
        s_Skipping = skipping;
    }

    bool skipsIntros() noexcept
    {
        return s_Skipping.load(std::memory_order_relaxed);
    }
}
