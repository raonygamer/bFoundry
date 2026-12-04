#pragma once
#include "../animation/ClipViewport.hpp"
#include "OptionColumns.hpp"
#include "OptionFooter.hpp"
#include <blackout/FlashClip.hpp>
#include <blackout/MenuFrame.hpp>
#include <blackout/OptionScreen.hpp>
#include <vector>

namespace ui
{
    class SetupValues
    {
    public:
        static void layout(const blackout::MenuFrame& frame);
        static bool publish(const blackout::ModAPI& api);

    private:
        using Clip = blackout::movie::ClipHandle;

        struct Part
        {
            Clip Handle;
            float Y;
            unsigned Row;
        };

        struct Row
        {
            Clip Label, Value;
            blackout::FlashText Caption, Setting;
            OptionColumns Columns;
        };

        explicit SetupValues(bool picture = false) :
            m_Picture(picture)
        {
        }

        bool bind(const blackout::MenuScript& script, Clip holder, unsigned focus, std::size_t count);
        void place(std::size_t index);
        bool draw(const blackout::MenuScript& script, const blackout::OptionScreen& screen);
        bool tick(const blackout::MenuScript& script);
        bool m_Picture{}, m_Initialized{};
        float m_Available{};
        static const blackout::ModAPI* s_API;
        static SetupValues s_Audio, s_Picture;
        float offsetFor(std::size_t index) const;
        ClipViewport m_Window;
        OptionFooter m_Footer;
        // the retail row the added rows copy their place and colours from
        Clip m_Holder, m_Selector, m_Template;
        std::vector<Part> m_Parts;
        // retail controls taken off the page
        std::vector<Clip> m_Hidden;
        std::vector<Row> m_Rows;
        std::vector<unsigned> m_Buttons;
        std::vector<float> m_Origins;
        float m_Pitch{}, m_Scale{ 1.f };
        std::uint32_t m_Font{};
        float m_Offset{};
    };
}
