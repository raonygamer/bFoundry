#include <foundry/interface/SceneFade.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Logger.hpp>
#include <foundry/Runner.hpp>
#include <foundry/black/FrontEnd.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>
#include <foundry/interface/MenuTiming.hpp>

#include <bjit/guest/Memory.hpp>

#include <array>
#include <cstdint>

namespace foundry::interface
{
    /// The steps of both fades and the screen effect started with the closing one.
    namespace
    {
        /// Last store of the closing screen effect's start, with the object holding the effect in EAX.
        ///
        /// @note movss [eax+0x830D0], xmm0 in MissionEnding::Update, after the stores of Rise and Hold.
        constexpr game::CodeSite EffectStart = { 0x0020DFDC, "F3 0F 11 80 D0 30 08 00 F3 0F 10 49 08" };
        constexpr bjit::guest::Address Rise = 0x830C8; ///< Seconds the effect takes to come up, a float.
        constexpr bjit::guest::Address Hold = 0x830CC; ///< Seconds it stays before it goes, a float.

        /// Reads how much of a step the menu speed adds to the game's own.
        ///
        /// @return Zero at the game's speed.
        float GetExtra() noexcept
        {
            return static_cast<float>(MenuTiming::GetFadeSpeed() - 1);
        }

        /// Draws the front end and lengthens the step its fade took.
        ///
        /// @param original The game's drawing, which shows the fade before it takes the step.
        void StepScreenFade(GOriginal<void()>& original)
        {
            const black::FrontEnd* frontEnd = black::FrontEnd::Get();
            const float left = frontEnd ? frontEnd->FadeLeft : 0.f;
            original();
            // Below zero the next draw shows the fade's end, as after the game's own last step.
            if (black::FrontEnd* drawn = black::FrontEnd::Get(); drawn && drawn == frontEnd && drawn->FadeLeft < left)
            {
                drawn->FadeLeft -= (left - drawn->FadeLeft) * GetExtra();
            }
        }

        /// Brings the closing fade's end nearer by what the menu speed adds to the frame, then shows it.
        ///
        /// @param original The game's update of the state.
        /// @param ending State of the completed mission.
        void StepMissionEnding(GOriginal<void(InRegister<bjit::guest::Register::ECX, GPointer<black::MissionEnding>>)>& original, GPointer<black::MissionEnding> ending)
        {
            const black::Game* game = black::Game::Get();
            // The update with the whole length ahead starts the effect, so it keeps its time.
            if (game && ending->End < game->Timer.Time + black::MissionEnding::Length)
            {
                ending->End -= game->Timer.Delta * GetExtra();
            }
            original(ending);
        }

        /// Shortens the closing screen effect as much as the fade it goes with.
        ///
        /// @param context EffectStart state on the title's thread.
        void ShortenEffect(bjit::hook::InstructionContext& context)
        {
            const bjit::guest::Address effect = context.GetRegister(bjit::guest::Register::EAX);
            const auto speed = static_cast<float>(MenuTiming::GetFadeSpeed());
            for (const bjit::guest::Address length : { Rise, Hold })
            {
                bjit::guest::Store(effect + length, bjit::guest::Load<float>(effect + length) / speed);
            }
        }
    }

    void FadeAtMenuSpeed(HookGroup& hooks)
    {
        if (!hooks.HookFunction(black::FrontEnd::Draw, &StepScreenFade))
        {
            Logger::Warn("interface: screen fade keeps its length: FrontEnd::draw not found");
        }
        constexpr std::array Sites = { EffectStart };
        if (game::Present(game::CodeSearch(*GetRunner().Machine), "the mission's closing fade", Sites) && hooks.HookFunction(black::MissionEnding::Update, &StepMissionEnding))
        {
            hooks.HookInstruction(EffectStart.Address, &ShortenEffect);
        }
    }
}
