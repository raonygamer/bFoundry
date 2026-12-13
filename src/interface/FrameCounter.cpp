#include <foundry/interface/FrameCounter.hpp>

#include <foundry/interface/GameCanvas.hpp>
#include <foundry/ui/FrameEnd.hpp>

#include <runner/Presentation.hpp>

#include <atomic>
#include <cmath>
#include <format>

namespace foundry::interface
{
    /// Counter placement, tint and shared visibility.
    namespace
    {
        /// Where the counter stands, and how high its text is, in the canvas's units.
        constexpr float Left = 8.f;
        constexpr float Top = 8.f;           ///< Inset from the upper edge in canvas units.
        constexpr float Size = 11.f;         ///< Height of the rate text in canvas units.
        constexpr float Ink = 186.f / 255.f; ///< Intensity shared by the three colour channels.

        std::atomic<bool> Shown = { false }; ///< Visibility setting read by the overlay callback.
    }

    void FrameCounter::SetShown(bool shown) noexcept
    {
        Shown = shown;
    }

    bool FrameCounter::IsShown() noexcept
    {
        return Shown;
    }

    bool FrameCounter::Install(ui::FrameEnd& frameEnd, GameCanvas& target)
    {
        if (!presentation)
        {
            return false;
        }
        canvas = &target;
        return frameEnd.Add("the frame counter", [this]
        {
            if (IsShown())
            {
                Draw();
            }
        }, ui::FrameEnd::Layer::Overlay);
    }

    void FrameCounter::Draw()
    {
        if (!canvas->IsAvailable())
        {
            return;
        }
        // In tenths of a frame a second.
        const auto rate = static_cast<std::int32_t>(std::lround(presentation->GetFramesPerSecond() * 10.0));
        if (rate != shown)
        {
            text = std::format("{}.{}", rate / 10, rate % 10);
            shown = rate;
        }
        if (!canvas->Begin())
        {
            return;
        }
        canvas->Text(text, Left, Top, Size, { Ink, Ink, Ink, 1.f }, true);
        canvas->End();
    }
}
