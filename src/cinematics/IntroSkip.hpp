#pragma once

namespace blackout
{
    class HookGroup;
    class Settings;
}

namespace blackout::cinematics
{
    // With the setting "cinematics.skip_intros", ends the films the game opens with, the
    // publishers' logos (LO_) and the introduction (02_), as soon as they start, as a press
    // would. The menus' looping backgrounds are left to play.
    void skipIntros(HookGroup& hooks, Settings& settings);
}
