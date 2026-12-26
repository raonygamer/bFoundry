#pragma once

#include <foundry/Export.hpp>

#include <cstdint>
#include <string>

namespace foundry::host
{
    class Presentation;
}

namespace foundry::text
{
    class NativeFont;
}

namespace foundry::ui
{
    class FrameEnd;
}

namespace foundry::interface
{
    class GameCanvas;
    class FrameStatistics;

    /// Draws the presentation rate at the top left after scenes, in a separate canvas pass.
    ///
    /// @note The frame-end handler draws on the title thread.
    class FOUNDRY_API FrameCounter
    {
    public:
        /// Creates a counter for the host presentation rate.
        ///
        /// @param display Borrowed presentation target, null when no frames are shown.
        explicit FrameCounter(foundry::host::Presentation* display) noexcept :
            presentation(display)
        {
        }

        /// Adds the counter to the overlay layer.
        ///
        /// @note Keep this counter and @p target alive while frame callbacks can run.
        /// @param frameEnd Dispatcher invoked after scene drawing.
        /// @param target Canvas used to draw the rate.
        /// @return False if there is no presentation or the frame-end callback cannot be registered.
        bool Install(ui::FrameEnd& frameEnd, GameCanvas& target);

        /// Adds the counter using the log overlay typeface.
        ///
        /// @param frameEnd Dispatcher invoked after scene drawing.
        /// @param target Canvas borrowed for the lifetime of the handler.
        /// @param font Borrowed developer font or null for the game font.
        /// @return False if the presentation or frame-end hook is unavailable.
        bool Install(ui::FrameEnd& frameEnd, GameCanvas& target, text::NativeFont* font);

        /// Publishes the measured output of a frame generation provider.
        ///
        /// @param rate Successful presentations per second including source frames, or zero on teardown.
        /// @note Callable from the presentation thread.
        static void SetOutputRate(float rate) noexcept;
        /// @return Whether the last swapchain sample included generated frames, even if the counter is hidden.
        static bool IsGenerating() noexcept;

        /// Changes the shared visibility setting.
        ///
        /// @param shown Whether the overlay handler should draw the counter.
        static void SetShown(bool shown) noexcept;
        /// Checks the shared visibility setting.
        ///
        /// @return True when the counter is requested, even without a presentation.
        static bool IsShown() noexcept;

        static constexpr int MinimumScale = 50;  ///< Smallest readout, in percent.
        static constexpr int MaximumScale = 300; ///< Largest readout, in percent.
        /// @param percent Size relative to the original counter, clamped to the supported range.
        static void SetScale(int percent) noexcept;
        /// @return Shared counter and graph scale in percent.
        static int GetScale() noexcept;
        /// @param enabled Show timings independently of compact counter visibility.
        static void SetDetailed(bool enabled) noexcept;
        /// @return Whether the frame history and hardware counters are visible.
        static bool IsDetailed() noexcept;

    private:
        /// Formats the rate only when the rounded value changes and skips unavailable canvas passes.
        ///
        /// @param font Borrowed developer font or null for the game font.
        /// @param details History when the expanded view is enabled, otherwise null.
        void Draw(text::NativeFont* font, FrameStatistics* details);

        foundry::host::Presentation* presentation; ///< Borrowed source of the measured host frame rate.
        GameCanvas* canvas = nullptr;              ///< Target borrowed on installation.
        /// The rate the text shows, in tenths, so that it is written again only as it changes.
        std::int32_t shown = -1;
        std::int32_t output = -1; ///< Measured output rate in tenths, zero without frame generation.
        std::string text;         ///< Cached decimal display of the last rounded rate.
    };
}
