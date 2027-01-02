#pragma once

#include <foundry/Export.hpp>
#include <foundry/host/render/NativeImage.hpp>

#include <array>
#include <chrono>
#include <string>
#include <string_view>
#include <vector>

namespace foundry::host
{
    class Presentation;
}

namespace foundry::text
{
    class NativeFont;
}

namespace foundry::interface
{
    class GameCanvas;

    /// Wall time between consecutive title frames, with the newest sample at the right.
    class FOUNDRY_API FrameHistory
    {
    public:
        using Clock = std::chrono::steady_clock;  ///< Monotonic title frame clock.
        static constexpr unsigned Capacity = 120; ///< Number of visible frame intervals.

        /// @param now Time of the frame-end callback. The first call only establishes the origin.
        void Record(Clock::time_point now) noexcept;
        /// @return Milliseconds at the requested column, zero before the graph fills.
        /// @param column Column from the left, less than Capacity.
        float GetTime(unsigned column) const noexcept;
        /// @return Nearest-rank 95th percentile in milliseconds, zero without samples.
        float GetPercentile() const noexcept;

    private:
        Clock::time_point previous = {};        ///< Most recent callback.
        std::array<float, Capacity> times = {}; ///< Circular buffer in milliseconds.
        unsigned next = 0;                      ///< Next column to overwrite.
        unsigned count = 0;                     ///< Valid samples, excluding leading empty columns.
        bool started = false;                   ///< Whether the previous timestamp is initialized.
    };

    /// Expanded FPS overlay. Keeps one texture and one reusable batch for the whole plot.
    class FOUNDRY_API FrameStatistics
    {
    public:
        /// @param output Owner of native images, borrowed until the frame handler is removed.
        explicit FrameStatistics(foundry::host::Presentation& output) noexcept;
        /// Releases the graph image.
        ~FrameStatistics();
        /// Native images have one owner.
        FrameStatistics(const FrameStatistics&) = delete;
        /// Native images cannot be shared by assignment.
        FrameStatistics& operator=(const FrameStatistics&) = delete;

        /// Clears the time origin and history when the overlay closes.
        void Reset() noexcept;
        /// Draws into the counter's open canvas pass.
        /// @param canvas Active interface canvas.
        /// @param font Developer typeface, null for game text.
        /// @param rate Formatted FPS including optional frame generation.
        /// @param scale Canvas units per reference pixel after user scaling.
        void Draw(GameCanvas& canvas, text::NativeFont* font, std::string_view rate, float scale);

    private:
        /// Refreshes the numeric readouts at the worker sampling rate.
        void Refresh();
        /// Submits all bars as one batch.
        /// @param canvas Active interface canvas.
        /// @param scale Canvas units per reference pixel.
        /// @param top Plot origin in reference pixels.
        void Plot(GameCanvas& canvas, float scale, float top);

        foundry::host::Presentation& presentation;             ///< Borrowed native drawing service.
        FrameHistory history;                                  ///< Intervals measured on the title thread.
        FrameHistory::Clock::time_point refresh = {};          ///< Next text refresh.
        std::array<std::string, 4> rows;                       ///< Frame timing, CPU, GPU and thermal readings.
        float ceiling = 0;                                     ///< Graph range in milliseconds.
        std::array<std::string, 2> labels;                     ///< Upper and middle grid values.
        std::uint32_t white = 0;                               ///< One opaque pixel tinted by the batch vertices.
        std::vector<foundry::host::render::NativeVertex> bars; ///< Reused triangle list in viewport pixels.
    };
}
