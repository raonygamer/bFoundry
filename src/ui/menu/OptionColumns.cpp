#include "OptionColumns.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

namespace ui
{
    namespace
    {
        std::string caption(const blackout::TextPresentation* provider, const char* text)
        {
            if (!text)
                return {};
            if (!provider)
                return text;
            std::string result;
            provider->caption(text, std::strlen(text), true, &result, [](void* out, const char* data, std::size_t size)
            {
                static_cast<std::string*>(out)->assign(data, size);
            });
            return result;
        }
    }

    void OptionColumns::Text::measure(std::string caption, const blackout::MenuFont* metrics, std::uint32_t font, bool force)
    {
        // The native font may publish new glyph advances while the page stays open.
        if (!force && !Ends.empty() && caption == Caption && (!metrics || !font || 15.f * metrics->measure(font, caption.c_str()) == Ends.back()))
            return;
        Caption = std::move(caption);
        Bytes.assign(1, 0);
        Ends.assign(1, 0.f);
        for (std::size_t i = 1; i <= Caption.size(); ++i)
        {
            if (i < Caption.size() && (static_cast<unsigned char>(Caption[i]) & 0xc0) == 0x80)
                continue;
            Bytes.push_back(i);
            const auto terminator = Caption[i];
            if (i < Caption.size())
                Caption[i] = 0;
            const float extent = metrics && font ? 15.f * metrics->measure(font, Caption.c_str()) : 8.f * float(Bytes.size() - 1);
            Ends.push_back(std::max(Ends.back(), extent));
            if (i < Caption.size())
                Caption[i] = terminator;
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
        const float travel = width - room;
        constexpr float speed = 25.f, hold = 1.f;
        const float leg = hold + travel / speed;
        const float phase = std::fmod(seconds, 2 * leg);
        const float forward = std::clamp((phase - hold) * speed, 0.f, travel);
        const float backward = std::clamp((2 * leg - phase) * speed, 0.f, travel);
        const float offset = std::min(forward, backward);
        const auto first = std::lower_bound(Ends.begin(), Ends.end(), (offset - .001f) / scale) - Ends.begin();
        const auto last = std::upper_bound(Ends.begin() + first, Ends.end(), (offset + room + .001f) / scale) - Ends.begin() - 1;
        X = begin + Ends[first] * scale - offset;
        Visible.assign(Caption, Bytes[first], Bytes[std::max(first, last)] - Bytes[first]);
    }

    void OptionColumns::copyColours(blackout::movie::ClipHandle source, blackout::movie::ClipHandle target) const
    {
        std::copy_n(source->Colours, std::size(source->Colours), target->Colours);
        if (!m_Enabled)
            target->Colours[0] = std::bit_cast<std::uint32_t>(.45f * std::bit_cast<float>(source->Colours[0]));
    }

    void OptionColumns::draw(const blackout::MenuScript& script, const blackout::MenuFont* metrics, std::uint32_t font, const blackout::TextPresentation* captions, blackout::FlashText label, blackout::FlashText value, const char* name, const char* setting, float scale, float room, bool icon, bool focused)
    {
        auto title = caption(captions, name);
        auto content = caption(captions, setting);
        const auto now = Clock::now();
        if (!m_Focused || content != m_Value.Caption || title != m_Label.Caption)
            m_Start = now;
        m_Focused = focused;
        m_Label.measure(std::move(title), metrics, font, font != m_Font);
        m_Value.measure(std::move(content), metrics, font, font != m_Font);
        m_Font = font;
        const float seconds = focused ? std::chrono::duration<float>(now - m_Start).count() : 0.f;
        const float gap = (icon ? 26.f : 10.f);
        const float available = std::max(0.f, room - gap);
        const float valueWidth = std::min(m_Value.Ends.back() * scale, std::max(available * .45f, available - m_Label.Ends.back() * scale));
        m_Label.place(0, m_Value.Caption.empty() && !icon ? room : available - valueWidth, scale, seconds, false);
        m_Value.place(room - valueWidth, room, scale, seconds, true);
        script.writeText(label, m_Label.Visible.c_str());
        script.writeText(value, m_Value.Visible.c_str());
    }
}
