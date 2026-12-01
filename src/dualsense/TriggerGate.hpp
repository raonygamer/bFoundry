#pragma once
#include "TriggerProfile.hpp"
#include <blackout/GamepadEffects.hpp>

namespace input
{
    class TriggerGate
    {
    public:
        blackout::AimPressure filter(const blackout::GamepadSample& sample, int weapon, const TriggerProfile& profile, unsigned feedback, std::uint8_t& left, std::uint8_t& right, blackout::TriggerGauges& gauges);

    private:
        int m_Weapon{ -1 }, m_AimOrigin{};
        char m_Sources[2]{};
        bool m_Pressed[2]{};
        float zoom(int raw, int weapon) const;
    };
}
