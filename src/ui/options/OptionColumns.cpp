#include <blackout/ui/options/OptionColumns.hpp>

#include <algorithm>
#include <cmath>

namespace blackout::ui::options
{
    namespace
    {
        // The menus draw their font this many times its own size.
        constexpr float FontScale = 15.f;
        // A character's width where there is no font to measure with.
        constexpr float FallbackWidth = 8.f;
        // The gap between the columns, and the share of the room the value keeps.
        constexpr float Gap = 10.f;
        constexpr float LeastValueShare = .45f;
        // How text too long for its column scrolls: its speed, and its pause at each end.
        constexpr float ScrollSpeed = 25.f;
        constexpr float ScrollHold = 1.f;
        constexpr float Tolerance = .001f;
    }

    void OptionColumns::Text::measure(std::string_view caption, GPointer<const Font> font, bool force)
    {
        if (!force && !Ends.empty() && caption == Caption)
        {
            return;
        }
        Caption = caption;
        Bytes.assign(1, 0);
        Ends.assign(1, 0.f);
        for (std::size_t index = 1; index <= Caption.size(); ++index)
        {
            // At each character's end: past its UTF-8 continuation bytes.
            if (index < Caption.size() && (static_cast<unsigned char>(Caption[index]) & 0xC0) == 0x80)
            {
                continue;
            }
            Bytes.push_back(index);
            const float extent = font ? FontScale * ui::measure(font, std::string_view(Caption).substr(0, index)) : FallbackWidth * static_cast<float>(Bytes.size() - 1);
            Ends.push_back(std::max(Ends.back(), extent));
        }
    }

    void OptionColumns::Text::place(float begin, float end, float scale, float seconds, bool right)
    {
        const float room = std::max(0.f, end - begin);
        const float width = Ends.back() * scale;
        if (width <= room)
        {
            X = right ? end - width : begin;
            Visible = Caption;
            return;
        }
        // Across and back, holding at each end.
        const float travel = width - room;
        const float leg = ScrollHold + travel / ScrollSpeed;
        const float phase = std::fmod(seconds, 2.f * leg);
        const float forward = std::clamp((phase - ScrollHold) * ScrollSpeed, 0.f, travel);
        const float backward = std::clamp((2.f * leg - phase) * ScrollSpeed, 0.f, travel);
        const float offset = std::min(forward, backward);
        const auto first = static_cast<std::size_t>(std::lower_bound(Ends.begin(), Ends.end(), (offset - Tolerance) / scale) - Ends.begin());
        const auto past = static_cast<std::size_t>(std::upper_bound(Ends.begin() + static_cast<std::ptrdiff_t>(first), Ends.end(), (offset + room + Tolerance) / scale) - Ends.begin());
        const std::size_t last = std::max(first, past == 0 ? 0 : past - 1);
        X = begin + Ends[first] * scale - offset;
        Visible.assign(Caption, Bytes[first], Bytes[last] - Bytes[first]);
    }

    void OptionColumns::draw(GPointer<const Font> font, TextBindings::Binding labelField, TextBindings::Binding valueField, std::string_view label, std::string_view value, float scale, float room, bool focused)
    {
        const Clock::time_point now = Clock::now();
        if (!m_Focused || value != m_Value.Caption || label != m_Label.Caption)
        {
            m_Start = now;
        }
        m_Focused = focused;
        const bool fontChanged = font != m_Font;
        m_Font = font;
        m_Label.measure(label, font, fontChanged);
        m_Value.measure(value, font, fontChanged);
        const float seconds = focused ? std::chrono::duration<float>(now - m_Start).count() : 0.f;
        const float available = std::max(0.f, room - Gap);
        const float valueWidth = std::min(m_Value.Ends.back() * scale, std::max(available * LeastValueShare, available - m_Label.Ends.back() * scale));
        m_Label.place(0.f, m_Value.Caption.empty() ? room : available - valueWidth, scale, seconds, false);
        m_Value.place(room - valueWidth, room, scale, seconds, true);
        TextBindings::write(labelField, m_Label.Visible);
        TextBindings::write(valueField, m_Value.Visible);
    }
}
