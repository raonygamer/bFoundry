#pragma once

#include <foundry/Export.hpp>

namespace foundry
{
    class HookGroup;
}

namespace foundry::interface
{
    /// Runs the game's black fades at the menu speed: the screen's, which loading, the menus and missions start,
    /// and a completed mission's, with the sound and the screen effect that go with it.
    ///
    /// @param hooks Group retaining the installed hooks until teardown. A fade whose code does not match keeps the
    ///              game's own length.
    FOUNDRY_API void FadeAtMenuSpeed(HookGroup& hooks);
}
