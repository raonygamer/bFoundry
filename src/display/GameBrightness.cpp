#include <foundry/display/GameBrightness.hpp>

#include <foundry/black/Black.hpp>
#include <foundry/black/Display.hpp>
#include <foundry/black/Game.hpp>

#include <algorithm>
#include <cmath>

namespace foundry::display::brightness
{
    namespace
    {
        /// Locates the current profile options.
        ///
        /// @return Borrowed game object or null during startup.
        black::Game* GetOptions() noexcept
        {
            return black::Game::Get();
        }
    }

    std::int32_t GetPercent() noexcept
    {
        const black::Game* const game = GetOptions();
        if (!game)
        {
            return -1;
        }
        const float level = game->Brightness * 100.f;
        return std::isfinite(level) ? std::clamp(static_cast<std::int32_t>(std::lround(level)), 0, 100) : Default;
    }

    void SetPercent(std::int32_t percent) noexcept
    {
        black::Game* const game = GetOptions();
        if (!game)
        {
            return;
        }
        percent = std::clamp(percent, 0, 100);
        game->Brightness = static_cast<float>(percent) * .01f;
        *black::PictureSetup::Brightness = percent;
        if (black::Display* const display = black::Display::Get())
        {
            display->Brightness = game->Brightness;
        }
    }
}
