#include <foundry/fixes/Physics.hpp>

#include <foundry/Runner.hpp>
#include <foundry/black/Camera.hpp>
#include <foundry/black/Character.hpp>
#include <foundry/black/Collision.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/black/Physics.hpp>
#include <foundry/fixes/BodyIntegrator.hpp>
#include <foundry/fixes/ConstraintSolver.hpp>
#include <foundry/fixes/FrameClock.hpp>
#include <foundry/fixes/RagdollPresentation.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <foundry/HookGroup.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

namespace foundry::fixes
{
    /// Solver integration, contact correction and particle timing sites.
    namespace
    {
        /// Source interval for the level's solver.
        ///
        /// @note The loader calls 0xDD2E0 at 0x1EDE37. Its XMM0 comes from the loading frame.
        ///       The title derives Step, Rate and GravityStep together at 0xDD319–0xDD357.
        constexpr game::CodeSite WorldInterval = { { 0x000DD2F9 }, "F3 0F 11 44 24 08 E8 ? ? ? ? 0F 28 90 60 03 00 00" };
        /// Addition of the speed-limited acceleration to the local input vector.
        ///
        /// @note Both the small-change branch at 0x1CC65F and the normalized path at
        ///       0x1CC69D reach this instruction before writing PlayerMovement::Direction.
        constexpr game::CodeSite Acceleration = { { 0x001CC6AB }, "0F 58 C8 0F 29 8E F0 00 00 00 0F 28 86 F0 00 00 00" };
        /// World projection of the player's local input before adding independent motion.
        ///
        /// @note 0x1CC760 and 0x1CC78E load the forward and right vectors from the previous
        ///       collision result. 0x1F0A4E replaces them with the view basis before each solve.
        constexpr game::CodeSite PlayerDirection = { { 0x001CC7B8 }, "0F 29 00 74 46 F3 0F 10 86 18 01 00 00" };
        /// Converts requested character speed to a displacement before the title applies limits.
        ///
        /// @note XMM2 receives the frame duration at 0x1F0A5E. It scales movement at 0x1F0AB5
        ///       and vertical speed at 0x1F0AD0 before the store to body +0x20 at 0x1F0B5B.
        constexpr game::CodeSite ProxyInterval = { { 0x001F0A63 }, "8D 50 60 8B 0A 89 4C 24 10 8B 4A 04 89 4C 24 14" };
        /// Sampling of the character's movement after the collision response.
        ///
        /// @note 0x1DFDDF computes displacement in XMM0. 0x1DFE04 and 0x1DFE65 derive
        ///       velocity and speed from the interval in XMM2.
        constexpr game::CodeSite ProxySample = { { 0x001DFDE2 }, "0F 29 44 24 20 8D BE A0 00 00 00 F3 0F 11 54 24 0C" };
        /// Completion of all character updates, including the local player's floor adjustment.
        constexpr game::CodeSite Grounded = { { 0x001F1295 }, "8B 47 1C 8B 35 ? ? ? ? 8D 97 D0 00 00 00" };
        /// Camera translation in XMM0, before copying into the render frame at 0xD2FEC.
        constexpr game::CodeSite EyePosition = { { 0x000D2F85 }, "0F 29 44 24 50 F3 0F 10 44 24 20 F3 0F 11 06" };
        /// First prediction of future body motion.
        ///
        /// @note A moving body's look ahead, in steps in XMM0: comiss xmm0, [constant], and lea edx, [esp+0x40]
        ///       for the next.
        constexpr game::CodeSite FirstLookAhead = { { 0x000E054A }, "0F 2F 05 ? ? ? ? 0F C6 D2 24 0F" };
        /// Subsequent motion prediction.
        ///
        /// @note The code forms ESP+0x40 in EDX with the horizon in XMM0.
        constexpr game::CodeSite NextLookAhead = { { 0x000E056D }, "8D 54 24 40 52 6A 01 6A 00 F3 0F 11" };

        /// Fraction of a simulation step retained between level updates on the title thread.
        struct PhysicsClock
        {
            GPointer<black::PhysicsWorld> World; ///< Solver whose time is accumulating.
            FrameCounter Steps;                  ///< Progress since the previous solve.
            bool Stepped = false;                ///< Whether this frame produced new body measurements.
            black::Vector4 Start = {};           ///< Feet immediately before solving.
            black::Vector4 End = {};             ///< Feet after grounding, invalidated by independent placement.
            bool Tracking = false;               ///< This step belongs to the local collision proxy.
        };

        thread_local PhysicsClock Clock; ///< Reset on level initialization even when the arena is reused.

        /// Lets the game derive all per-step quantities from its original interval.
        ///
        /// @param context Initial step duration in the low lane of XMM0.
        void InitializeWorld(bjit::hook::InstructionContext& context)
        {
            Clock = {};
            context.GetXMM(0).F32[0] = FrameClock::GetRetailSeconds();
        }

        /// Identifies characters driven by the movement vector stored in a collision proxy.
        ///
        /// @param actor Character updated by the level.
        /// @return True for the body store at 0x1F0B5B. The branch at 0x1F0AEB and the
        ///         direct movement branch at 0x1F0AEF instead integrate the character every frame.
        bool UsesProxy(const black::Character& actor)
        {
            return actor.Physics && !actor.Physics->Dynamic && !actor.DirectMotion;
        }

        /// @param level Owner of the timer used for both input and dynamics.
        /// @return Elapsed simulation time in console steps.
        double Elapsed(const black::World& level) noexcept
        {
            return static_cast<double>(level.Timer.Delta) / FrameClock::GetRetailSeconds();
        }

        /// Updates the speed ramp once per solve. Previewing the clock leaves the actual
        /// step to the world update, even when the controller is idle or absent.
        ///
        /// @param context Increment in XMM0 and previous movement vector in XMM1.
        void Accelerate(bjit::hook::InstructionContext& context)
        {
            const auto* level = black::World::Get();
            if (!level || !UsesProxy(level->Local))
                return;
            auto preview = Clock.Steps;
            if (!preview.Advance(Elapsed(*level)))
            {
                for (float& component : context.GetXMM(0).F32)
                    component = 0.f;
            }
        }

        /// Keeps the last solved contact frame for player input between physics updates.
        ///
        /// @param context Controller in ESI, player in EDX and projected velocity in XMM0.
        /// @note For an unoffset fixture, 0x116F0 copies the body axes directly. On the first
        ///       frame after solving, the title still has those axes on the character.
        void ProjectMovement(bjit::hook::InstructionContext& context)
        {
            if (!Clock.World || Clock.Stepped)
                return;
            const auto actor = GPointer<black::Character>(context.GetRegister(bjit::guest::Register::EDX));
            if (!UsesProxy(*actor))
                return;
            const auto assembly = actor->Physics->Assembly;
            if (!assembly || !assembly->Count || !assembly->Fixtures)
                return;
            const auto& fixture = *assembly->Fixtures;
            const auto body = fixture.Body;
            if (fixture.Offset || !body || body->World != Clock.World)
                return;

            const auto movement = GPointer<black::PlayerMovement>(context.GetRegister(bjit::guest::Register::ESI));
            const auto& input = movement->Direction;
            auto& projected = context.GetXMM(0);
            for (std::size_t axis = 0; axis < 3; ++axis)
                projected.F32[axis] = body->AxisZ[axis] * input[2] - body->AxisX[axis] * input[0];
        }

        /// Expresses movement in the same interval as the body receiving it.
        ///
        /// @param context Duration in XMM2 and character in EDI.
        void MoveProxy(bjit::hook::InstructionContext& context)
        {
            const auto actor = GPointer<black::Character>(context.GetRegister(bjit::guest::Register::EDI));
            if (UsesProxy(*actor))
                context.GetXMM(2).F32[0] = FrameClock::GetRetailSeconds();
        }

        /// Keeps the last velocity available to animation and handoff until a new sample arrives.
        ///
        /// @param context Displacement in XMM0 and character in ESI.
        void MeasureProxy(bjit::hook::InstructionContext& context)
        {
            const auto actor = GPointer<black::Character>(context.GetRegister(bjit::guest::Register::ESI));
            if (!Clock.World || !UsesProxy(*actor))
                return;
            const float interval = FrameClock::GetRetailSeconds();
            context.GetXMM(2).F32[0] = interval;
            if (!Clock.Stepped)
            {
                for (std::size_t axis = 0; axis < 3; ++axis)
                    context.GetXMM(0).F32[axis] = actor->Velocity[axis] * interval;
            }
        }

        /// Records the endpoint after the title has placed the feet on the floor.
        void MeasureFeet(bjit::hook::InstructionContext&)
        {
            if (Clock.Tracking && Clock.Stepped)
            {
                if (const auto* level = black::World::Get())
                    Clock.End = level->Local.Position;
            }
        }

        /// Smooths only the collision displacement. Look, lean and eye height run every frame.
        ///
        /// @param context Display camera in EDI and the view translation in XMM0.
        void PlaceView(bjit::hook::InstructionContext& context)
        {
            if (!Clock.Tracking)
                return;
            const auto* player = black::Camera::Get();
            const auto camera = GPointer<black::GameCamera>(context.GetRegister(bjit::guest::Register::EDI));
            if (!player || !player->Active || camera->Target.Get() != &player->View)
                return;

            const float remaining = 1.f - Clock.Steps.GetProgress();
            auto& position = context.GetXMM(0);
            for (std::size_t axis = 0; axis < 3; ++axis)
                position.F32[axis] += (Clock.Start[axis] - Clock.End[axis]) * remaining;
        }

        /// Advances all phases of dynamics together, independently of presentation.
        ///
        /// @param presentation Skin data for the renderer.
        /// @param original Title update including preparation, solve, writeback and notifications.
        /// @param system Level physics owner passed by the world update.
        /// @note 0x1F126A runs after movement and before post-update listeners. A skipped update
        ///       must publish an empty impact list just as 0xE0C5F does before collecting new hits.
        void UpdatePhysics(RagdollPresentation& presentation, GOriginal<black::PhysicsSystem::Update>& original, GPointer<black::PhysicsSystem> system)
        {
            const auto* level = black::World::Get();
            if (!level || !system || !system->Active || !system->Active->World)
            {
                Clock = {};
                presentation.Reset();
                return original(system);
            }

            const auto world = system->Active->World;
            if (world != Clock.World)
            {
                Clock = { world, {} };
                presentation.Reset();
            }
            // The game built this frame's skin at 0x1F0957 with the previous update's bodies.
            const float poseTime = Clock.Steps.GetProgress();
            Clock.Stepped = Clock.Steps.Advance(Elapsed(*level));
            presentation.Update(*system, poseTime, Clock.Stepped);
            const auto& player = level->Local;
            if (Clock.Stepped)
            {
                Clock.Tracking = UsesProxy(player);
                Clock.Start = player.Position;
            }
            else
            {
                if (Clock.Tracking && (Clock.End != player.Position || !UsesProxy(player)))
                    Clock.Tracking = false;
                // 0x1DFE07 derives actor velocity from this frame's displacement. The next
                // frame includes the root change at 0xDDAFF, which is not inherited motion.
                for (std::size_t i = 0; i < system->Ragdolls.size(); ++i)
                {
                    auto& slot = system->Ragdolls[i];
                    if (system->Occupied[i] && !slot.Started)
                        black::Ragdoll::Prepare(GPointer<black::Ragdoll>::Of(&slot));
                }
                system->ImpactCount = 0;
                return;
            }
            original(system);
        }

        /// Consumes the prepared response pool in list order with one host entry per world step.
        ///
        /// @param world Owner of the active body list passed in ECX at 0x75696.
        /// @note The loop at 0x76870 follows Next to the inline sentinel. Each ID indexes
        ///       one 64-byte response, independently of the body's place in the list.
        void IntegrateBodies(GOriginal<black::PhysicsWorld::Solve>&, GPointer<black::PhysicsWorld> world)
        {
            const BodyIntegrator step = { *world, 1.f, true };
            const GPointer<black::PhysicsBody> end(bjit::guest::ToAddress(world->BodyListEnd.data()));
            auto* const responses = world->Responses.Get();
            for (auto body = world->FirstBody; body && body != end; body = body->Next)
            {
                step.Integrate(*body, responses[body->ID], *body->Properties);
            }
        }

        /// Multiplies a scalar limit, spin or correction by the elapsed fraction of a console step.
        ///
        /// @tparam XMM Register number holding the scalar in its low lane.
        /// @param context State immediately before the value is consumed.
        template <std::uint32_t XMM>
        void Scale(bjit::hook::InstructionContext& context)
        {
            context.GetXMM(XMM).F32[0] *= FrameClock::GetShare();
        }

        /// Converts the ragdoll prediction horizon from level time to a full physics interval.
        ///
        /// @param context Level in EAX and frame distance or prediction duration in XMM0.
        /// @note 0xE0545 and 0xE0560 read the level timer even while the world steps at its retail rate.
        void LookAhead(bjit::hook::InstructionContext& context)
        {
            const auto level = GPointer<black::World>(context.GetRegister(bjit::guest::Register::EAX));
            if (const float delta = level->Timer.Delta; delta > 0.f)
                context.GetXMM(0).F32[0] *= FrameClock::GetRetailSeconds() / delta;
        }
    }

    bool BodyIntegrator::IsScheduled(const black::PhysicsWorld& world) noexcept
    {
        return Clock.World.Get() == &world;
    }

    void SchedulePhysics(HookGroup& hooks, RagdollPresentation& presentation)
    {
        constexpr std::array Sites = { WorldInterval, Acceleration, PlayerDirection, ProxyInterval, ProxySample, Grounded, EyePosition, FirstLookAhead, NextLookAhead };
        if (!black::Ragdoll::Prepare || !black::PhysicsSystem::Step || !black::PhysicsWorld::Integrate || !game::Present(game::CodeSearch(*GetRunner().Machine), "the dynamics' step", Sites) || !presentation.Install(hooks) || !InstallConstraintSolver(hooks))
        {
            return;
        }
        hooks.HookInstruction(WorldInterval.Address, &InitializeWorld);
        hooks.HookInstruction(Acceleration.Address, &Accelerate);
        hooks.HookInstruction(PlayerDirection.Address, &ProjectMovement);
        hooks.HookInstruction(ProxyInterval.Address, &MoveProxy);
        hooks.HookInstruction(ProxySample.Address, &MeasureProxy);
        hooks.HookInstruction(Grounded.Address, &MeasureFeet);
        hooks.HookInstruction(EyePosition.Address, &PlaceView);
        hooks.HookFunction(black::PhysicsSystem::Step, [&presentation](GOriginal<black::PhysicsSystem::Update>& original, GPointer<black::PhysicsSystem> system)
        {
            UpdatePhysics(presentation, original, system);
        });
        hooks.HookFunction(black::PhysicsWorld::Integrate, &IntegrateBodies);
        hooks.HookInstruction(FirstLookAhead.Address, &LookAhead);
        hooks.HookInstruction(NextLookAhead.Address, &LookAhead);
    }

    namespace
    {
        /// Start of the update shared by all fragments.
        ///
        /// @note The update of all shards and debris: push ebp; mov ebp, esp; and esp, -16.
        constexpr game::CodeSite UpdateDebris = { { 0x001690D0 }, "55 8B EC 83 E4 F0 81 EC B4 00 00 00" };
        /// Per-step decrement of remaining life.
        ///
        /// @note A shard's lifetime and its delay, counted in steps: dec word [ebx+0x10A], and dec eax for the
        ///       delay at [ebx+0x108].
        constexpr game::CodeSite ShardLifetime = { { 0x00169160 }, "66 FF 8B 0A 01 00 00 66 83 BB 0A 01" };
        /// Delay decrement preceding the store to EBX+0x108.
        ///
        /// @note The game decrements EAX at 0x1691CF.
        constexpr game::CodeSite ShardDelay = { { 0x001691CF }, "48 8B FB 81 C6 64 11 01 00 66 89 83" };
        /// Change applied to angular motion.
        ///
        /// @note Its spin per step in XMM1, before the spin's change is added: addss xmm1, [ebx+0xF8].
        constexpr game::CodeSite ShardSpin = { { 0x00169368 }, "F3 0F 58 8B F8 00 00 00 F3 0F 10 83" };
        /// Angle store after applying spin.
        ///
        /// @note Its angle turned by the spin in XMM1, as it is stored: movss [ebx+0xF4], xmm0.
        constexpr game::CodeSite ShardTurn = { { 0x001693A2 }, "F3 0F 11 83 F4 00 00 00 89 54 24 4C" };
        /// Integration of the velocity increment.
        ///
        /// @note Its velocity's and its position's change per step in XMM0, as they are added: addps xmm1, xmm0.
        constexpr game::CodeSite ShardVelocity = { { 0x001693ED }, "0F 58 C8 0F 29 08 0F 28 00 0F 28 4C" };
        /// Integration of displacement.
        ///
        /// @note The addps at 0x1693FB adds XMM0 to XMM1.
        constexpr game::CodeSite ShardPosition = { { 0x001693FB }, "0F 58 C8 83 C4 04 0F 29 0A 81 C6 64" };

        /// Offset of the previous angle in a fragment.
        ///
        /// @note ShardTurn writes EBX+0xF4.
        constexpr std::uint32_t ShardAngle = 0xF4;

        FrameCounter DebrisSteps; ///< Fractional clock shared by all fragments in an update.
        bool DebrisCounts = true; ///< Whether this update consumes a lifetime and delay tick.

        /// Decides once for all shards whether a full console step has elapsed.
        void OnUpdateDebris(bjit::hook::InstructionContext&)
        {
            DebrisCounts = DebrisSteps.Advance();
        }

        /// Skips a lifetime or delay decrement on fractional steps.
        ///
        /// @note Between console steps, the counts stay where they were. The flags the decrements leave are set
        ///       again before they are read.
        /// @param context State at the pending decrement.
        void HoldCount(bjit::hook::InstructionContext& context)
        {
            if (!DebrisCounts)
            {
                context.Skip();
            }
        }

        /// Recomputes the angle from the previous value and this frame's fraction of spin.
        ///
        /// @param context ShardTurn state with the fragment in EBX and spin in XMM1.
        void Turn(bjit::hook::InstructionContext& context)
        {
            const float angle = bjit::guest::Load<float>(context.GetRegister(bjit::guest::Register::EBX) + ShardAngle);
            context.GetXMM(0).F32[0] = angle + context.GetXMM(1).F32[0] * FrameClock::GetShare();
        }

        /// Scales the four lanes of the pending velocity or position change.
        ///
        /// @param context State with the increment in XMM0 immediately before addition.
        void Move(bjit::hook::InstructionContext& context)
        {
            const float share = FrameClock::GetShare();
            for (float& lane : context.GetXMM(0).F32)
            {
                lane *= share;
            }
        }
    }

    void StepDebrisInFrameTime(HookGroup& hooks)
    {
        constexpr std::array Sites = { UpdateDebris, ShardLifetime, ShardDelay, ShardSpin, ShardTurn, ShardVelocity, ShardPosition };
        if (!game::Present(game::CodeSearch(*GetRunner().Machine), "debris' step", Sites))
        {
            return;
        }
        hooks.HookInstruction(UpdateDebris.Address, &OnUpdateDebris);
        hooks.HookInstruction(ShardLifetime.Address, &HoldCount);
        hooks.HookInstruction(ShardDelay.Address, &HoldCount);
        hooks.HookInstruction(ShardSpin.Address, &Scale<1>);
        hooks.HookInstruction(ShardTurn.Address, &Turn);
        hooks.HookInstruction(ShardVelocity.Address, &Move);
        hooks.HookInstruction(ShardPosition.Address, &Move);
    }
}
