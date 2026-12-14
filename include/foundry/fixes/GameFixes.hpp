#pragma once

#include <foundry/Export.hpp>

#include <foundry/fixes/FilmUpdate.hpp>
#include <foundry/fixes/RagdollPresentation.hpp>
#include <foundry/hooks/OwnedHookGroup.hpp>

namespace foundry::fixes
{
    /// Owns the runtime's corrections for assumptions BLACK made about the console.
    ///
    /// @note Construct before the title runs and destroy after it stops. A fix is skipped if its required code
    ///       differs.
    class FOUNDRY_API GameFixes
    {
    public:
        /// Installs independent fixes first and enables time-dependent fixes only if the frame clock can run.
        ///
        /// @param machine Machine with the title loaded and its symbols resolved, borrowed for the lifetime of
        ///        the hooks.
        /// @param consoleTiming Keep the console's 30 Hz steps and skip all fixes requiring the variable frame
        ///        clock.
        GameFixes(bjit::guest::Machine& machine, bool consoleTiming);

        /// Checks whether simulation steps follow measured time.
        ///
        /// @return True if variable timing was requested and the frame clock was installed.
        bool UsesFrameTime() const noexcept
        {
            return frameTime;
        }

        /// Provides access to the shared player update hook.
        ///
        /// @return The dispatcher owned by this group until destruction.
        FilmUpdate& GetFilms() noexcept
        {
            return films;
        }

    private:
        FilmUpdate films;                 ///< Shared dispatch for features adjusting the front-end films.
        RagdollPresentation presentation; ///< Character transforms owned through the last draw.
        hooks::OwnedHookGroup hooks;      ///< Registrations removed when this owner is destroyed.
        bool frameTime = false;           ///< Whether hooks depending on measured frame intervals can be used.
    };
}
