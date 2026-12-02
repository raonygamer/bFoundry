#pragma once
#include <algorithm>
#include <blackout/GPointer.hpp>
#include <blackout/Padding.hpp>

namespace retail
{
    struct GameTimer
    {
        blackout::Padding<12> BeforeSteps;
        std::uint32_t WholeSteps, PartialSteps, Unknown, Divisor;
        float Delta, Time;

        double steps() const
        {
            return WholeSteps + static_cast<double>(PartialSteps) / std::max(Divisor, 1u);
        }

        static const blackout::GPointer<blackout::GPointer<GameTimer>> World;
    };

    inline constexpr blackout::GPointer<blackout::GPointer<GameTimer>> GameTimer::World{ 0x2D45D4 };
    static_assert(offsetof(GameTimer, Divisor) == 0x18 && offsetof(GameTimer, Delta) == 0x1C && offsetof(GameTimer, Time) == 0x20);

}
