#pragma once

#include <foundry/Export.hpp>

#include <cstdint>
#include <string>

namespace runner
{
    class Presentation;
}

namespace foundry::ui
{
    class FrameEnd;
}

namespace foundry::interface
{
    class GameCanvas;

    /// Draws the presentation rate at the top left after scenes, in a separate canvas pass.
    ///
    /// @note The frame-end handler draws on the title thread.
    class FOUNDRY_API FrameCounter
    {
    public:
        /// Creates a counter for the host presentation rate.
        ///
        /// @param display Borrowed presentation target, null when no frames are shown.
        explicit FrameCounter(runner::Presentation* display) noexcept :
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

        /// Changes the shared visibility setting.
        ///
        /// @param shown Whether the overlay handler should draw the counter.
        static void SetShown(bool shown) noexcept;
        /// Checks the shared visibility setting.
        ///
        /// @return True when the counter is requested, even without a presentation.
        static bool IsShown() noexcept;

    private:
        /// Formats the rate only when the rounded value changes and skips unavailable canvas passes.
        void Draw();

        runner::Presentation* presentation; ///< Borrowed source of the measured host frame rate.
        GameCanvas* canvas = nullptr;       ///< Target borrowed on installation.
        /// The rate the text shows, in tenths, so that it is written again only as it changes.
        std::int32_t shown = -1;
        std::string text; ///< Cached decimal display of the last rounded rate.
    };
}
