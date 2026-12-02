#pragma once
#include <blackout/Preferences.hpp>

namespace input
{
    struct InputValue
    {
        enum class Format
        {
            Sensitivity,
            Toggle,
            DeadZone,
            Percent
        };
        blackout::Preference Default;
        Format Display;
        int Minimum{}, Maximum{}, Increment{};
        static constexpr float RetailDeadZone = .2f;
        void validate(blackout::Preference& entry) const;
        void describe(blackout::Preference& entry, int step, char* text, std::size_t size) const;
    };
}
