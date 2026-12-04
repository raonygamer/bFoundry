#include "GameBrightness.hpp"
#include "../RetailDisplay.hpp"
#include <algorithm>
#include <blackout/GPointer.hpp>
#include <blackout/Padding.hpp>
#include <cmath>
#include <cstdint>

namespace display
{
    namespace
    {
        // US image. SetGammaLevel, the picture setup's native, stores the level over 100 in the options and the
        // display, and the level itself where the page reads it back.
        struct GameOptions
        {
            blackout::Padding<0x20158> BeforeBrightness;
            float Brightness;
        };

        constexpr blackout::GPointer<blackout::GPointer<GameOptions>> s_Options{ 0x2D45F0 };
        constexpr blackout::GPointer<std::int32_t> s_PageLevel{ 0x2F417C };
        static_assert(offsetof(GameOptions, Brightness) == 0x20158);
    }

    int GameBrightness::percent()
    {
        const auto options = *s_Options;
        if (!options)
            return -1;
        const float level = options->Brightness * 100.f;
        return std::isfinite(level) ? std::clamp(static_cast<int>(std::lround(level)), 0, 100) : Default;
    }

    void GameBrightness::set(int percent)
    {
        const auto options = *s_Options;
        if (!options)
            return;
        percent = std::clamp(percent, 0, 100);
        options->Brightness = static_cast<float>(percent) * 0.01f;
        *s_PageLevel = percent;
        if (const auto shown = *RetailDisplay::Current)
            shown->Brightness = options->Brightness;
    }
}
