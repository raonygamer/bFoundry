#pragma once
#include "FrameClock.hpp"

namespace simulation
{
    class FrameCounter
    {
    public:
        bool advance()
        {
            m_Phase += FrameClock::share();
            if (m_Phase < 1.f)
                return false;
            m_Phase -= 1.f;
            return true;
        }

    private:
        float m_Phase{};
    };
}
