#include <foundry/fixes/GameFixes.hpp>

#include <foundry/fixes/ActorCapacity.hpp>
#include <foundry/fixes/BankReads.hpp>
#include <foundry/fixes/DiscJobs.hpp>
#include <foundry/fixes/FrameClock.hpp>
#include <foundry/fixes/FrontEnd.hpp>
#include <foundry/fixes/GlowHistory.hpp>
#include <foundry/fixes/LedgeClimb.hpp>
#include <foundry/fixes/LevelLoad.hpp>
#include <foundry/fixes/LoaderWait.hpp>
#include <foundry/fixes/Passages.hpp>
#include <foundry/fixes/Physics.hpp>
#include <foundry/fixes/PhysicsCapacity.hpp>
#include <foundry/fixes/PickupPool.hpp>
#include <foundry/fixes/PoolRelease.hpp>
#include <foundry/fixes/ProfileMessages.hpp>
#include <foundry/fixes/SoundCountdowns.hpp>
#include <foundry/fixes/StreamSlots.hpp>
#include <foundry/fixes/UnitResidency.hpp>
#include <foundry/fixes/WeaponPool.hpp>
#include <foundry/fixes/Weapons.hpp>
#include <foundry/fixes/detail/WeaponVoices.hpp>
#include <foundry/game/CharacterDrawing.hpp>
#include <foundry/script/UnitLoader.hpp>

namespace foundry::fixes
{
    GameFixes::GameFixes(bjit::guest::Machine& machine, bool consoleTiming) :
        films(machine),
        hooks(machine)
    {
        OrderBankReads(hooks);
        PostDiscJobsInOrder(hooks);
        ServiceStreamsInTurn(hooks);
        RunDiscJobsBackToBack(hooks);
        EmptyPoolsAfterFrames(hooks);
        PickupPool::Install(hooks);
        WeaponPool::Install(hooks);
        WeaponVoices::Install(hooks);
        PhysicsCapacity::Install(hooks);
        ActorCapacity::Install(hooks);
        UnitResidency::Install(hooks);
        Passages::Install(hooks);
        LedgeClimb::Install(hooks);
        SkipLoaderWait(hooks);
        LoadLevelsWithoutFrames(hooks);
        ShortenProfileMessages(hooks);
        ResetGlowOnViewmodelChange(hooks);
        game::ObserveCharacters(hooks);
        script::ObserveUnits(hooks);
        // The rest scale what the game does each step by the frame clock's.
        if (consoleTiming || !FrameClock::Install(hooks))
        {
            return;
        }
        frameTime = true;
        PaceLoadingScreens(hooks);
        CountSoundsInConsoleFrames(hooks);
        StepPhysicsInFrameTime(hooks);
        StepDebrisInFrameTime(hooks);
        RouteWeaponSounds(hooks);
        TimeWeaponsInFrameTime(hooks);
        MovePlayerInFrameTime(hooks);
        TimeMenusInFrameTime(hooks);
        TimeFilmsInFrameTime(films);
    }
}
