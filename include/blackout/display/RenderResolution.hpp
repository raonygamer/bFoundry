#pragma once

#include <blackout/Export.hpp>

#include <cstdint>
#include <string>

namespace brunner
{
    class Presentation;
}

namespace blackout::display
{
    // The resolution the game renders at, as a percent of the window's height: bRunner
    // renders the game's surfaces scaled alike, so that the frame it presents is that high.
    class BLACKOUT_API RenderResolution
    {
    public:
        static constexpr std::int32_t LeastPercent = 20;
        static constexpr std::int32_t MostPercent = 200;
        static constexpr std::int32_t Step = 5;
        static constexpr std::int32_t DefaultPercent = 100;

        explicit RenderResolution(brunner::Presentation& presentation) noexcept :
            m_Presentation(presentation)
        {
        }

        std::int32_t percent() const noexcept
        {
            return m_Percent;
        }

        // Sets the percent, clamped, and has bRunner render at it from the next frame on.
        void setPercent(std::int32_t percent) noexcept;

        // Moves the percent by steps of Step, wrapping around past either end.
        void step(int steps) noexcept;

        // The percent and the size it renders at now, as "100% (2560x1440)".
        std::string label() const;

    private:
        brunner::Presentation& m_Presentation;
        std::int32_t m_Percent = DefaultPercent;
    };
}
