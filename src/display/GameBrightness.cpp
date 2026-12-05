#include <blackout/display/GameBrightness.hpp>

#include <blackout/game/Address.hpp>
#include <blackout/interface/HUDLayout.hpp>

#include <blackout/Padding.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace blackout::display::brightness
{
    namespace
    {
        // The profile's options (USA default.xbe). SetGammaLevel, the picture setup's
        // native, stores the level over 100 here and in the display, and the level itself
        // where the page reads it back.
        struct GameOptions
        {
            static constexpr game::Address Current = { 0x002D45F0 };

            Padding<0x20158> Unknown0;
            float Brightness;
        };

        static_assert(offsetof(GameOptions, Brightness) == 0x20158);

        constexpr game::Address PageLevel = { 0x002F417C };

        GameOptions* options() noexcept
        {
            const auto options = bjit::load<bjit::Address>(GameOptions::Current);
            return options != 0 ? bjit::toPointer<GameOptions>(options) : nullptr;
        }
    }

    std::int32_t percent() noexcept
    {
        const GameOptions* const game = options();
        if (!game)
        {
            return -1;
        }
        const float level = game->Brightness * 100.f;
        return std::isfinite(level) ? std::clamp(static_cast<std::int32_t>(std::lround(level)), 0, 100) : Default;
    }

    void setPercent(std::int32_t percent) noexcept
    {
        GameOptions* const game = options();
        if (!game)
        {
            return;
        }
        percent = std::clamp(percent, 0, 100);
        game->Brightness = static_cast<float>(percent) * .01f;
        bjit::store<std::int32_t>(PageLevel, percent);
        if (interface::layout::Display* const display = interface::layout::Display::current())
        {
            display->Brightness = game->Brightness;
        }
    }
}
