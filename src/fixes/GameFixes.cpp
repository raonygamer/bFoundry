#include <blackout/fixes/GameFixes.hpp>

#include <blackout/fixes/DiscJobs.hpp>
#include <blackout/fixes/FrameClock.hpp>
#include <blackout/fixes/FrontEnd.hpp>
#include <blackout/fixes/LoaderWait.hpp>
#include <blackout/fixes/Physics.hpp>
#include <blackout/fixes/ProfileMessages.hpp>
#include <blackout/fixes/SoundCountdowns.hpp>
#include <blackout/fixes/StreamSlots.hpp>
#include <blackout/fixes/Weapons.hpp>

namespace blackout::fixes
{
    GameFixes::GameFixes(bjit::Recompiler& recompiler, const GSymbolTable& symbols, bool consoleTiming) :
        m_Films(recompiler),
        m_Hooks(recompiler)
    {
        postDiscJobsInOrder(m_Hooks);
        serviceStreamsInTurn(m_Hooks);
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
        timeFilmsInFrameTime(m_Films);
    }
}
