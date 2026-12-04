#pragma once
#include "MonitorList.hpp"
#include <blackout/ModAPI.hpp>
#include <blackout/OptionActions.hpp>
#include <blackout/Presentation.hpp>
#include <blackout/SettingValues.hpp>

namespace display
{
    class DisplaySettings
    {
    public:
        enum class Control
        {
            Monitor,
            Mode,
            Output,
            Render,
            WorldFOV,
            ModelFOV,
            VSync,
            HDR,
            Limit,
            Brightness
        };
        static constexpr char Service[] = "display.settings.1";
        static bool publish(const blackout::ModAPI& api);
        static void begin();
        static const blackout::OptionActions& actions();
        static const blackout::SettingValues& controls();

    private:
        struct Placement
        {
            std::string Device;
            blackout::WindowMode Mode = blackout::WindowMode::Borderless;
            Resolution Size;
            bool operator==(const Placement&) const = default;
        };

        static DisplaySettings s_Instance;
        const blackout::ModAPI* m_API{};
        MonitorList m_Monitors;
        Placement m_Active, m_Pending;
        int m_Scale = 100, m_Limit = 1;
        bool m_VSync = true, m_HDR = true;
        void applyPlacement();
        void applyFrame();
        void persist();
        void reset();
        void value(Control control, int step, char* text, std::size_t size);
    };
}
