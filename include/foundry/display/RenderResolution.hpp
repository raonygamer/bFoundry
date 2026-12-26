#pragma once

#include <foundry/Export.hpp>

#include <cstdint>
#include <string>

namespace foundry::host
{
    class Presentation;
}

namespace foundry::display
{
    /// The resolution the game renders at, as a percent of the window's height: bRunner renders the game's
    /// surfaces scaled alike, so that the frame it presents is that high.
    class FOUNDRY_API RenderResolution
    {
    public:
        static constexpr std::int32_t LeastPercent = 20;    ///< Lower render height limit as a percentage of output height.
        static constexpr std::int32_t MostPercent = 200;    ///< Upper render height limit as a percentage of output height.
        static constexpr std::int32_t PercentStep = 5;      ///< Percentage points per menu step.
        static constexpr std::int32_t DefaultPercent = 100; ///< Match the window's output height.

        /// Associates the scale control with an output.
        ///
        /// @param presenter Presentation service borrowed throughout this object's life.
        explicit RenderResolution(foundry::host::Presentation& presenter) noexcept :
            presentation(presenter)
        {
        }

        /// Reads the last requested scale.
        ///
        /// @return Render height as a percentage of output height.
        std::int32_t GetPercent() const noexcept
        {
            return percent;
        }

        /// Clamps the scale and requests it for the next frame.
        ///
        /// @param requested Desired percentage of output height.
        void SetPercent(std::int32_t requested) noexcept;

        /// Cycles by PercentStep increments, wrapping in either direction.
        ///
        /// @param steps Signed number of menu positions.
        void Step(int steps) noexcept;

        /// Formats the scale and estimated render height.
        ///
        /// @return Percentage and height in pixels, or just the percentage when output height is unknown.
        std::string GetLabel() const;

    private:
        foundry::host::Presentation& presentation; ///< Receives scale changes and reports output size.
        std::int32_t percent = DefaultPercent;     ///< Last requested percentage within the supported interval.
    };
}
