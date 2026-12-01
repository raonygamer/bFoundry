#include "OptionColumns.hpp"
#include <algorithm>

namespace ui
{
    void OptionColumns::begin(X86Context& cpu, const blackout::MenuFont* metrics)
    {
        m_Metrics = metrics;
        m_Font = metrics ? metrics->current(cpu) : 0;
    }
    void OptionColumns::measure(std::string& previous, const char* shown, bool value)
    {
        if (!m_Font || !shown || previous == shown)
            return;
        previous = shown;
        auto& width = value ? m_ValueWidth : m_LabelWidth;
        width = std::max(width, m_Metrics->measure(m_Font, shown));
    }
    float OptionColumns::fit(float scale, float focusScale, float minimumColumn, float room, bool hasIcons)
    {
        const float highlighted = scale * focusScale;
        const float column = std::max(minimumColumn, (2.f + 15.f * m_LabelWidth) * highlighted + 12.f + (hasIcons ? 24.f : 0.f));
        const float width = column + (2.f + 15.f * m_ValueWidth) * highlighted;
        const float fit = std::clamp((room - 10.f) / std::max(1.f, width), .1f, 1.f);
        m_ValueX = column * fit;
        m_Scale = scale * fit;
        return width * fit;
    }

    void OptionColumns::fit(const OptionLayout& layout, blackout::movie::ClipHandle selector, bool hasIcons)
    {
        using namespace blackout::movie;
        const auto& bar = layout.Selector;
        const float room = 640.f + (m_Metrics ? m_Metrics->horizontalInset() : 0.f) - layout.StageX - 16.f;
        const float width = fit(layout.Scale, layout.FocusScale, layout.ValueColumn, room, hasIcons);
        const float right = std::min(room, std::max(bar.Tick, width + 10.f));
        constexpr float left = -5.f;
        m_SelectionScale = (right - left) / (bar.Tick - left);
        if (!blackout::movie::character(selector) || selector->Data->Frame != 9)
            return;
        for (auto part = firstChild(selector); part; part = part->Next)
        {
            switch (depth(part))
            {
            case 1:
                part->Transform.A = bar.Box * m_SelectionScale;
                break;
            case 5:
                part->Transform.X = bar.Line + right - bar.Tick;
                break;
            case 7:
                part->Transform.X = right;
                break;
            case 11:
                part->Transform.A = m_SelectionScale;
                part->Transform.X = left + (bar.Scan - left) * m_SelectionScale;
                break;
            }
        }
    }
}
