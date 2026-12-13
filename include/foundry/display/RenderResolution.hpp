#pragma once

#include <foundry/Export.hpp>

#include <cstdint>
#include <string>

namespace runner
{
    class Presentation;
}

namespace foundry::display
{
    // The resolution the game renders at, as a percent of the window's height: bRunner
    // renders the game's surfaces scaled alike, so that the frame it presents is that high.
    class FOUNDRY_API RenderResolution
    {
    public:
        static constexpr std::int32_t LeastPercent = 20;
        static constexpr std::int32_t MostPercent = 200;
        static constexpr std::int32_t PercentStep = 5;
        static constexpr std::int32_t DefaultPercent = 100;

        explicit RenderResolution(runner::Presentation& presenter) noexcept :
            presentation(presenter)
        {
        }

        std::int32_t GetPercent() const noexcept
        {
            return percent;
        }

        // Sets the percent, clamped, and has bRunner render at it from the next frame on.
        void SetPercent(std::int32_t requested) noexcept;

        // Moves the percent by steps of PercentStep, wrapping around past either end.
        void Step(int steps) noexcept;

        // The percent and the size it renders at now, as "100% (2560x1440)".
        std::string GetLabel() const;

    private:
        runner::Presentation& presentation;
        std::int32_t percent = DefaultPercent;
    };
}
