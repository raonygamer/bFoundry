#include "fixes/GameFixes.hpp"

#include "fixes/FrameClock.hpp"
#include "fixes/FrontEnd.hpp"
#include "fixes/LoaderWait.hpp"
#include "fixes/Physics.hpp"
#include "fixes/ProfileMessages.hpp"
#include "fixes/SoundCountdowns.hpp"
#include "fixes/Weapons.hpp"

namespace blackout::fixes
{
    GameFixes::GameFixes(bjit::Recompiler& recompiler, const GSymbolTable& symbols, bool consoleTiming) :
        m_Hooks(recompiler)
    {
        skipLoaderWait(m_Hooks, symbols);
        shortenProfileMessages(m_Hooks);
        // The rest scale what the game does each step by the frame clock's.
        if (consoleTiming || !FrameClock::install(m_Hooks))
        {
            return;
        }
        m_FrameTime = true;
        countSoundsInConsoleFrames(m_Hooks);
        stepPhysicsInFrameTime(m_Hooks);
        stepDebrisInFrameTime(m_Hooks);
        timeWeaponsInFrameTime(m_Hooks, symbols);
        movePlayerInFrameTime(m_Hooks);
        timeMenusInFrameTime(m_Hooks);
        timeFilmsInFrameTime(m_Hooks);
    }
}
