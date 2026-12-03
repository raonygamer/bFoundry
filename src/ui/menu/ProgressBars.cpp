#include "ProgressBars.hpp"
#include <algorithm>

namespace ui
{
    ProgressBars ProgressBars::s_Instance;

    bool ProgressBars::publish(const blackout::ModAPI& api)
    {
        static constexpr blackout::HUDLayer s_Layer{ visible, draw };
        return api.publishService("hud.layer.blackout-runtime.menu-progress", &s_Layer);
    }

    void ProgressBars::clear()
    {
        std::lock_guard lock(s_Instance.m_Mutex);
        s_Instance.m_Count = 0;
    }

    void ProgressBars::add(const Bar& bar)
    {
        std::lock_guard lock(s_Instance.m_Mutex);
        if (s_Instance.m_Count == s_Maximum)
            return;
        s_Instance.m_Bars[s_Instance.m_Count++] = bar;
        s_Instance.m_Placed = std::chrono::steady_clock::now();
    }

    bool ProgressBars::visible()
    {
        std::lock_guard lock(s_Instance.m_Mutex);
        return s_Instance.m_Count && std::chrono::steady_clock::now() - s_Instance.m_Placed < s_Lifetime;
    }

    void ProgressBars::draw(const blackout::HUDCanvas& canvas)
    {
        // the menu's ink, framed and filled as the title's own sliders are
        constexpr float ink = 186 / 255.f, line = 1.f, gap = 2.f;
        std::lock_guard lock(s_Instance.m_Mutex);
        const float inset = (canvas.Width - 640.f) * .5f;
        for (std::size_t i = 0; i < s_Instance.m_Count; ++i)
        {
            const auto& bar = s_Instance.m_Bars[i];
            const float x = bar.Left + inset, y = bar.Top;
            canvas.rectangle(x, y, bar.Width, bar.Height, 0, .5f);
            canvas.rectangle(x, y, bar.Width, line, ink, 1);
            canvas.rectangle(x, y + bar.Height - line, bar.Width, line, ink, 1);
            canvas.rectangle(x, y + line, line, bar.Height - 2 * line, ink, 1);
            canvas.rectangle(x + bar.Width - line, y + line, line, bar.Height - 2 * line, ink, 1);
            const float filled = (bar.Width - 2 * gap) * std::clamp(bar.Value, 0.f, 1.f);
            if (filled > 0)
                canvas.rectangle(x + gap, y + gap, filled, bar.Height - 2 * gap, 1, 1);
        }
    }
}
