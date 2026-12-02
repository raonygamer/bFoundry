#pragma once

namespace blackout
{
    struct MenuAnimationRate
    {
        unsigned (*Speed)();

        unsigned speed() const
        {
            return Speed();
        }
    };

    inline constexpr char MenuAnimationRateService[] = "interface.menu.animation.rate.1";
}
