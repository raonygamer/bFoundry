#pragma once

#include <blackout/Export.hpp>

#include <blackout/ui/MenuFont.hpp>
#include <blackout/ui/TextBindings.hpp>

#include <chrono>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace blackout::ui::options
{
    // A row's label and value side by side in its room: the label from the left, the value
    // right-aligned, measured in the menus' font. Text too long for its column scrolls
    // across it and back while the row has the focus.
    class BLACKOUT_API OptionColumns
    {
    public:
        // Writes label and value into their fields for this frame; room is the row's
        // width and scale its clips', in the holder's units.
        void draw(GPointer<const Font> font, TextBindings::Binding labelField, TextBindings::Binding valueField, std::string_view label, std::string_view value, float scale, float room, bool focused);

        // Where the label and the value start across the row.
        float labelX() const noexcept
        {
            return m_Label.X;
        }

        float valueX() const noexcept
        {
            return m_Value.X;
        }

    private:
        using Clock = std::chrono::steady_clock;

        struct BLACKOUT_API Text
        {
            std::string Caption;
            std::string Visible;
            // Where each character starts in Caption, and where the text up to it ends.
            std::vector<std::size_t> Bytes;
            std::vector<float> Ends;
            float X = 0.f;

            void measure(std::string_view caption, GPointer<const Font> font, bool force);
            void place(float begin, float end, float scale, float seconds, bool right);
        };

        Text m_Label;
        Text m_Value;
        Clock::time_point m_Start = {};
        GPointer<const Font> m_Font;
        bool m_Focused = false;
    };
}
