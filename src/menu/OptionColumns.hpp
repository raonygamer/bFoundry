#pragma once
#include "OptionLayout.hpp"
#include <blackout/FlashClip.hpp>
#include <blackout/MenuFont.hpp>
#include <string>

namespace ui
{
    class OptionColumns
    {
    public:
        void begin(X86Context& cpu, const blackout::MenuFont* metrics);
        void measure(std::string& previous, const char* shown, bool value);
        float fit(float scale, float focusScale, float minimumColumn, float room, bool hasIcons);
        void fit(const OptionLayout& layout, blackout::movie::ClipHandle selector, bool hasIcons);
        float scale() const
        {
            return m_Scale;
        }
        float valueX() const
        {
            return m_ValueX;
        }
        float selectionScale() const
        {
            return m_SelectionScale;
        }

    private:
        const blackout::MenuFont* m_Metrics{};
        std::uint32_t m_Font{};
        float m_LabelWidth{}, m_ValueWidth{}, m_Scale{ 1 }, m_ValueX{}, m_SelectionScale{ 1 };
    };
}
