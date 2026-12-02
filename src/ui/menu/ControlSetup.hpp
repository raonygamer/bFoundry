#pragma once
#include <array>
#include <blackout/FlashClip.hpp>
#include <blackout/MenuFrame.hpp>
#include <blackout/OptionScreen.hpp>

namespace ui
{
    class ControlSetup
    {
    public:
        static void layout(const blackout::MenuFrame& frame);
        static bool publish(const blackout::ModAPI& api);

    private:
        using Clip = blackout::movie::ClipHandle;

        struct Row
        {
            const char* Name;
            Clip Handle;
            blackout::FlashText Caption;
        };

        static bool tick(const blackout::MenuScript& script);
        bool bind(const blackout::MenuScript& script, Clip holder, unsigned focus);
        static ControlSetup s_Instance;
        static const blackout::ModAPI* s_API;
        Clip m_Holder, m_Anchor;
        float m_Pitch{};
        std::array<Row, 2> m_Rows{ { { "BO_KeyboardSetup" }, { "BO_ControllerSetup" } } };
    };
}
