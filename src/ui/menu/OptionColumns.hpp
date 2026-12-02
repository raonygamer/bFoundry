#pragma once
#include <blackout/FlashClip.hpp>
#include <blackout/MenuFont.hpp>
#include <blackout/MenuPage.hpp>
#include <blackout/TextPresentation.hpp>
#include <chrono>
#include <string>
#include <vector>

namespace ui
{
    class OptionColumns
    {
    public:
        void setEnabled(bool enabled)
        {
            m_Enabled = enabled;
        }

        bool enabled() const
        {
            return m_Enabled;
        }

        void copyColours(blackout::movie::ClipHandle source, blackout::movie::ClipHandle target) const;
        void draw(const blackout::MenuScript& script, const blackout::MenuFont* metrics, std::uint32_t font, const blackout::TextPresentation* captions, blackout::FlashText label, blackout::FlashText value, const char* name, const char* setting, float scale, float room, bool icon, bool focused);

        float labelX() const
        {
            return m_Label.X;
        }

        float valueX() const
        {
            return m_Value.X;
        }

    private:
        using Clock = std::chrono::steady_clock;

        struct Text
        {
            std::string Caption, Visible;
            std::vector<std::size_t> Bytes;
            std::vector<float> Ends;
            float X{};
            void measure(std::string caption, const blackout::MenuFont* metrics, std::uint32_t font, bool force);
            void place(float begin, float end, float scale, float seconds, bool right);
        };

        Text m_Label, m_Value;
        Clock::time_point m_Start{};
        std::uint32_t m_Font{};
        bool m_Focused{}, m_Enabled{ true };
    };
}
