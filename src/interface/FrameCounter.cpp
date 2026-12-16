#include <foundry/interface/FrameCounter.hpp>

#include <foundry/interface/GameCanvas.hpp>
#include <foundry/ui/FrameEnd.hpp>
#include <foundry/ui/debug/ToastStyle.hpp>

#include <runner/Presentation.hpp>

#include <atomic>
#include <cmath>
#include <format>
#include <iterator>

namespace foundry::interface
{
    /// Compact toast at the canvas origin, independent of the menu scale.
    namespace
    {
        namespace toast = ui::debug::toast;

        constexpr float Unit = 480.f / 1080.f;                  ///< Canvas units per reference pixel.
        constexpr float Size = toast::TextSize * Unit;          ///< Height of the readout.
        constexpr float Bar = toast::BarWidth * Unit;           ///< Width of the accent stripe.
        constexpr float Padding = 6.f * Unit;                   ///< Horizontal inset inside the stripe.
        constexpr float Top = 3.f * Unit;                       ///< Vertical inset above and below the text.
        constexpr float Height = Size + 2 * Top;                ///< Full panel height.
        constexpr auto Ink = ui::scene::RGBA(0xE8, 0xF4, 0xED); ///< Light text on the toast backing.
        std::atomic<std::int32_t> OutputRate = 0;               ///< Tenths of a frame per second including interpolation.
        std::atomic<bool> Shown = { false };                    ///< Visibility setting read by the overlay callback.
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
        return Install(frameEnd, target, nullptr);
    }

    void FrameCounter::SetOutputRate(float rate) noexcept
    {
        OutputRate.store(static_cast<std::int32_t>(std::lround(rate * 10.f)), std::memory_order_relaxed);
    }

    bool FrameCounter::Install(ui::FrameEnd& frameEnd, GameCanvas& target, text::NativeFont* font)
    {
        if (!presentation)
        {
            return false;
        }
        canvas = &target;
        return frameEnd.Add("the frame counter", [this, font]
        {
            if (IsShown())
            {
                Draw(font);
            }
        }, ui::FrameEnd::Layer::Overlay);
    }

    void FrameCounter::Draw(text::NativeFont* font)
    {
        if (!canvas->IsAvailable())
        {
            return;
        }
        // In tenths of a frame a second.
        const auto rate = static_cast<std::int32_t>(std::lround(presentation->GetFramesPerSecond() * 10.0));
        const auto total = OutputRate.load(std::memory_order_relaxed);
        if (rate != shown || total != output)
        {
            text = std::format("{}.{}", rate / 10, rate % 10);
            if (total > 0)
            {
                std::format_to(std::back_inserter(text), " (FG {}.{})", total / 10, total % 10);
            }
            shown = rate;
            output = total;
        }
        if (!canvas->Begin())
        {
            return;
        }
        const ui::scene::TextFont face = font ? ui::scene::TextFont(*font) : ui::scene::TextFont();
        const float width = canvas->Measure(text, Size, face) + 2 * Padding;
        canvas->Rectangle(0, 0, Bar, Height, toast::Accent);
        canvas->Rectangle(Bar, 0, width, Height, toast::Curtain);
        canvas->Text(text, Bar + Padding, Top, Size, Ink, false, face);
        canvas->End();
    }
}
