#include <foundry/interface/FrameCounter.hpp>

#include <foundry/interface/GameCanvas.hpp>
#include <foundry/ui/FrameEnd.hpp>

#include <runner/Presentation.hpp>

#include <atomic>
#include <cmath>
#include <format>

namespace foundry::interface
{
    namespace
    {
        // Where the counter stands, and how high its text is, in the canvas's units.
        constexpr float Left = 8.f;
        constexpr float Top = 8.f;
        constexpr float Size = 11.f;
        constexpr float Ink = 186.f / 255.f;

        std::atomic<bool> s_Shown = { false };
    }

    void FrameCounter::setShown(bool shown) noexcept
    {
        s_Shown = shown;
    }

    bool FrameCounter::shown() noexcept
    {
        return s_Shown;
    }

    bool FrameCounter::install(ui::FrameEnd& frameEnd, GameCanvas& canvas)
    {
        if (!m_Presentation)
        {
            return false;
        }
        m_Canvas = &canvas;
        return frameEnd.add("the frame counter", [this]
        {
            if (shown())
            {
                draw();
            }
        }, ui::FrameEnd::Layer::Overlay);
    }

    void FrameCounter::draw()
    {
        if (!m_Canvas->available())
        {
            return;
        }
        // In tenths of a frame a second.
        const auto rate = static_cast<std::int32_t>(std::lround(m_Presentation->framesPerSecond() * 10.0));
        if (rate != m_Shown)
        {
            m_Text = std::format("{}.{}", rate / 10, rate % 10);
            m_Shown = rate;
        }
        if (!m_Canvas->begin())
        {
            return;
        }
        m_Canvas->text(m_Text, Left, Top, Size, { Ink, Ink, Ink, 1.f }, true);
        m_Canvas->end();
    }
}
