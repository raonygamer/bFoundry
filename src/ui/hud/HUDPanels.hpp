#pragma once
#include <blackout/HUDPanels.hpp>
#include <blackout/InputPolling.hpp>
#include <blackout/KeyboardBindings.hpp>
#include <blackout/ModAPI.hpp>
#include <blackout/PointerInput.hpp>

namespace ui
{
    class HUDPanels
    {
    public:
        static bool publish(const blackout::ModAPI& api);

    private:
        static HUDPanels s_Instance;
        const blackout::PointerInput* m_Pointer{};
        const blackout::KeyboardHardware* m_Keyboard{};
        const blackout::InputPolling* m_Ports{};

        struct Input
        {
            float X{}, Y{};
            bool Click{}, Down{}, Moved{};
            unsigned Keys{};
        };

        Input sample(blackout::PanelState&, float width, bool tabbed) const;
        static blackout::PanelResult draw(const blackout::HUDCanvas&, const blackout::PanelView&, blackout::PanelState&);
        static blackout::PanelResult drawTabbed(const blackout::HUDCanvas&, const blackout::PanelTabs&, const blackout::PanelView&, blackout::PanelState&);
        static blackout::PanelResult present(const blackout::HUDCanvas&, const blackout::PanelTabs*, const blackout::PanelView&, blackout::PanelState&);
        static void notice(const blackout::HUDCanvas&, const char*, const char*);
    };
}
