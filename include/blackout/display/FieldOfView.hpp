#pragma once

#include <blackout/Export.hpp>

namespace blackout
{
    class HookGroup;
}

namespace blackout::display
{
    inline constexpr int ConsoleFieldOfView = 70;
    inline constexpr int LeastFieldOfView = 45;
    inline constexpr int MostFieldOfView = 140;

    // Widens or narrows the player's view from the console's 70 degrees to the one set,
    // and with it the frustum the game culls by and the size it gives particles, so that
    // what is in view is drawn as it should be. Aiming down a sight blends back to the
    // sight's own magnification. The weapon in hand is drawn with the world's view: drawing
    // it with a view of its own needs bRunner to draw a group of the game's draws with a
    // projection of their own, which it does not offer. Places its hooks where the game's
    // code is as it expects; false where it is not.
    BLACKOUT_API bool widenView(HookGroup& hooks);

    // The field of view in degrees, from LeastFieldOfView to MostFieldOfView, which the
    // hooks take up from the next frame on. Thread-safe.
    BLACKOUT_API void setFieldOfView(int degrees);
    BLACKOUT_API int fieldOfView() noexcept;
}
