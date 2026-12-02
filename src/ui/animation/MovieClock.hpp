#pragma once
#include <chrono>
#include <cstdint>

namespace ui
{
    class MovieClock
    {
    public:
        static MovieClock& instance();
        void sample();

        std::uint32_t milliseconds() const
        {
            return m_Milliseconds;
        }

    private:
        std::uint32_t m_Milliseconds{};
        std::chrono::steady_clock::time_point m_Previous{};
        double m_Fraction{};
    };
}
