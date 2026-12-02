#pragma once
#include <blackout/ModAPI.hpp>
#include <chrono>

namespace ui
{
    class MovieClock
    {
    public:
        static bool start(const blackout::ModAPI& api);

    private:
        std::uint32_t advance();
        std::chrono::steady_clock::time_point m_Previous{};
        double m_Fraction{};
    };
}
