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
        bool tick(const blackout::ModAPI& api, const blackout::MenuScript& script, const blackout::OptionActions& actions);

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
