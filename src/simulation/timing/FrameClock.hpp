#pragma once
#include <blackout/GPointer.hpp>
#include <blackout/ModAPI.hpp>
#include <blackout/Padding.hpp>

namespace simulation
{
    struct GameTimer
    {
        blackout::Padding<12> BeforeSteps;
        std::uint32_t WholeSteps, PartialSteps, Unknown, Divisor;
        float Delta, Time;
        double steps() const;
        static const blackout::GPointer<blackout::GPointer<GameTimer>> World;
    };

    inline constexpr blackout::GPointer<blackout::GPointer<GameTimer>> GameTimer::World{ 0x2D45D4 };
    static_assert(offsetof(GameTimer, Divisor) == 0x18 && offsetof(GameTimer, Delta) == 0x1C && offsetof(GameTimer, Time) == 0x20);

    class FrameClock
    {
    public:
        static bool start(const blackout::ModAPI& api);
        static float seconds();
        static float retailSeconds();
        static float share();
        static float wholeFrames(float wait, float rest);
    };
}
