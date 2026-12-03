#pragma once
#include <array>
#include <blackout/FlashClip.hpp>
#include <blackout/MenuPage.hpp>
#include <blackout/OptionActions.hpp>

namespace ui
{
    class OptionFooter
    {
    public:
        enum class Result
        {
            Idle,
            Invoked, // one of the screen's actions ran
            Details  // the player asked for the focused row's page
        };

        // While the focused row has a page, offering it takes the place of the screen's apply action.
        Result tick(const blackout::ModAPI& api, const blackout::MenuScript& script, const blackout::OptionActions* actions, bool details);

    private:
        struct Item
        {
            blackout::movie::ClipHandle Clip;
            blackout::FlashText Field;
            int Key{};
            bool Held{ true };
        };

        std::array<Item, 2> m_Items{};
        blackout::movie::ClipHandle m_Legend;
    };
}
