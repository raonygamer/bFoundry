#include <blackout/display/GameBrightness.hpp>

#include <blackout/black/Black.hpp>
#include <blackout/fixes/WorldLayout.hpp>
#include <blackout/interface/HUDLayout.hpp>

#include <algorithm>
#include <cmath>

namespace blackout::display::brightness
{
    namespace
    {
        fixes::layout::Game* options() noexcept
        {
            return fixes::layout::Game::get();
        }
    }

    std::int32_t percent() noexcept
    {
        const fixes::layout::Game* const game = options();
        if (!game)
        {
            return -1;
        }
        const float level = game->Brightness * 100.f;
        return std::isfinite(level) ? std::clamp(static_cast<std::int32_t>(std::lround(level)), 0, 100) : Default;
    }

    void setPercent(std::int32_t percent) noexcept
    {
        fixes::layout::Game* const game = options();
        if (!game)
        {
            return;
        }
        percent = std::clamp(percent, 0, 100);
        game->Brightness = static_cast<float>(percent) * .01f;
        *black::PictureSetup::brightness = percent;
        if (interface::layout::Display* const display = interface::layout::Display::current())
        {
            display->Brightness = game->Brightness;
        }
    }
}
