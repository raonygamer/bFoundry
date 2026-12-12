#include <foundry/fixes/GameFixes.hpp>

#include <foundry/fixes/DiscJobs.hpp>
#include <foundry/fixes/FrameClock.hpp>
#include <foundry/fixes/FrontEnd.hpp>
#include <foundry/fixes/LoaderWait.hpp>
#include <foundry/fixes/Physics.hpp>
#include <foundry/fixes/ProfileMessages.hpp>
#include <foundry/fixes/SoundCountdowns.hpp>
#include <foundry/fixes/StreamSlots.hpp>
#include <foundry/fixes/Weapons.hpp>

namespace foundry::fixes
{
    GameFixes::GameFixes(bjit::guest::Machine& recompiler, bool consoleTiming) :
        m_Films(recompiler),
        m_Hooks(recompiler)
    {
        postDiscJobsInOrder(m_Hooks);
        serviceStreamsInTurn(m_Hooks);
        skipLoaderWait(m_Hooks);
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
        timeWeaponsInFrameTime(m_Hooks);
        movePlayerInFrameTime(m_Hooks);
        timeMenusInFrameTime(m_Hooks);
        timeFilmsInFrameTime(m_Films);
    }
}
