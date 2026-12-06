#pragma once

#include <blackout/Export.hpp>

#include <blackout/fixes/FilmUpdate.hpp>
#include <blackout/hooks/OwnedHookGroup.hpp>

#include <blackout/GSymbol.hpp>

namespace blackout::fixes
{
    // What BLACK assumed of the console that does not hold here, fixed in its code: placed
    // as it is made, before the title runs, and removed as it is destroyed, once the title
    // has stopped. Each fix checks the game's code where it changes it, and is left out
    // where the code differs.
    class BLACKOUT_API GameFixes
    {
    public:
        // symbols names the game's functions the fixes hook. With consoleTiming, the game
        // keeps the console's 30 frames a second and its steps of a thirtieth, and only the
        // fixes that do not depend on the frame rate apply.
        GameFixes(bjit::Recompiler& recompiler, const GSymbolTable& symbols, bool consoleTiming);

        // Whether the game's clock follows the time frames take, so that the game may run
        // at the display's rate rather than the console's.
        bool frameTime() const noexcept
        {
            return m_FrameTime;
        }

        // The front end's film update, which features that change the films add to.
        FilmUpdate& films() noexcept
        {
            return m_Films;
        }

    private:
        FilmUpdate m_Films;
        hooks::OwnedHookGroup m_Hooks;
        bool m_FrameTime = false;
    };
}
