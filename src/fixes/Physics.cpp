#include <foundry/fixes/Physics.hpp>

#include <foundry/Runner.hpp>
#include <foundry/black/Physics.hpp>
#include <foundry/fixes/BodyIntegrator.hpp>
#include <foundry/fixes/ConstraintSolver.hpp>
#include <foundry/fixes/FrameClock.hpp>
#include <foundry/fixes/detail/Separation.hpp>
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
        /// The last candidate has zero length and ESI still points to the empty array.
        /// @note USA 0x71CEE subtracts the array address from the returned end pointer even
        ///       when that pointer is null. Both shape projectors then overrun the stack.
        constexpr game::CodeSite NoAxis = { 0x00071CA3, "33 C0 5F 5E 5B 8B E5 5D C3 5F 8B C6 5E 5B 8B E5 5D C3" };

        /// @param context State on the empty-axis return path only.
        void SeparateOverlap(bjit::hook::InstructionContext& context)
        {
            using bjit::guest::Register;
            const GPointer<const black::CollisionAxes> first(context.GetRegister(Register::EBX));
            const GPointer<const black::CollisionAxes> second(context.GetRegister(Register::EDI));
            const GPointer<black::Vector4> output(context.GetRegister(Register::ESI));
            *output = CoincidentAxis(*first, *second);
            context.GetRegister(Register::EAX) = (output + 1).GetAddress();
            context.Skip();
        }

        /// Point before integration begins.
        ///
        /// @note The dynamics' step, with the world's update about to run: mov ecx, [edi+0x354].
        constexpr game::CodeSite UpdateWorld = { 0x001F11CD, "8B 8F 54 03 00 00 8B 11 8D 77 30 FF" };
        /// Store of the per-body damping gain.
        ///
        /// @note A body's damping, its linear and angular gains in XMM0 and XMM1: movss [esp+0xC], xmm1.
        constexpr game::CodeSite BodyDamping = { 0x00077D9B, "F3 0F 11 4C 24 0C 8D 54 24 0C F3 0F" };
        /// Comparison preparation for rotation speed.
        ///
        /// @note XMM1 is squared before limiting XMM2 at 0x77E3C. The body receives XMM2 at +0x30 (0x77F31).
        constexpr game::CodeSite AngularLimit = { 0x00077DFF, "F3 0F 59 C9 0F 2F C1 0F 28 E0 76 37" };
        /// Comparison preparation for translation speed.
        ///
        /// @note XMM1 is squared before limiting XMM3 at 0x77EB1. The body receives XMM3 at +0x20 (0x77F26).
        constexpr game::CodeSite LinearLimit = { 0x00077E74, "F3 0F 59 C9 0F 2F C1 0F 28 E8 76 37" };
        /// Increment used to retire a stationary body.
        ///
        /// @note The body's count toward rest, under the rest limit: inc dword [esi+0xAC].
        constexpr game::CodeSite CountRest = { 0x00077EE9, "FF 86 AC 00 00 00 8B 80 8C 03 00 00" };
        /// Correction of the separation between connected bodies.
        ///
        /// @note A joint's correction of the gap between its bodies, the gap in XMM1 and the bodies' motion in
        ///       XMM2: movaps xmm3, [esp+0x1F8].
        constexpr game::CodeSite JointGap = { 0x00078B0F, "0F 28 9C 24 F8 01 00 00 0F 28 C1 0F" };
        /// Beginning of the joint limit correction.
        ///
        /// @note A joint's limits on the stack, low at ESP+0x60 and high at ESP+0x80, before it returns its
        ///       bodies within them: movaps xmm0, [ebx+0xA0].
        constexpr game::CodeSite JointReturn = { 0x00079327, "0F 28 83 A0 00 00 00 8B 4C 24 2C 0F" };
        /// Lower correction for the first constrained axis.
        ///
        /// @note The first and later axes' low and high corrections, in XMM0 and XMM6, as they are stored: movss
        ///       [esp+0x70], and [esp+0x74].
        constexpr game::CodeSite FirstLow = { 0x0007941E, "F3 0F 11 44 24 70 F3 0F 10 46 24 F3" };
        /// Upper correction for the first axis.
        ///
        /// @note The store to ESP+0x74 takes XMM0.
        constexpr game::CodeSite FirstHigh = { 0x00079429, "F3 0F 11 44 24 74 F3 0F 11 44 24 78" };
        /// Lower correction for a subsequent axis.
        ///
        /// @note The store to ESP+0x70 takes XMM6.
        constexpr game::CodeSite NextLow = { 0x00079464, "F3 0F 11 74 24 70 F3 0F 10 76 24 F3" };
        /// Upper correction for a subsequent axis.
        ///
        /// @note The store to ESP+0x74 takes XMM6.
        constexpr game::CodeSite NextHigh = { 0x0007946F, "F3 0F 11 74 24 74 F3 0F 11 74 24 78" };
        /// @note At MINSS XMM0, [ESP+0x18], XMM0 holds relative linear travel, XMM1 the solver
        ///       frequency. The following store saves the reach before the gravity comparison.
        constexpr game::CodeSite ContactReach = { 0x000A1928, "F3 0F 5D 44 24 18 F3 0F 11 44 24 1C 0F 28 C1 F3 0F 59 C1" };
        /// First prediction of future body motion.
        ///
        /// @note A moving body's look ahead, in steps in XMM0: comiss xmm0, [constant], and lea edx, [esp+0x40]
        ///       for the next.
        constexpr game::CodeSite FirstLookAhead = { 0x000E054A, "0F 2F 05 ? ? ? ? 0F C6 D2 24 0F" };
        /// Subsequent motion prediction.
        ///
        /// @note The code forms ESP+0x40 in EDX with the horizon in XMM0.
        constexpr game::CodeSite NextLookAhead = { 0x000E056D, "8D 54 24 40 52 6A 01 6A 00 F3 0F 11" };

        /// The world's rest limit as the game set it, and whether this step counts toward rest at the console's
        /// rate.
        struct RestCount
        {
            black::PhysicsWorld* World = nullptr; ///< Identifies the solver world whose threshold was sampled.
            float Limit = 0.f;                    ///< Latest threshold supplied by the title.
            float Written = 0.f;                  ///< Last scaled value, used to detect a replacement by the title.
            FrameCounter Steps;                   ///< Fractional console steps accumulated for this world.
            std::uint8_t Ticks = 1;               ///< Elapsed console intervals toward sleep.
        };

        RestCount Rest; ///< Baseline and decision shared by all bodies in the current world.

        /// Adapts the current world's integration and squared rest threshold to a positive frame duration,
        /// resetting the baseline on a world change.
        void StepWorld(bjit::hook::InstructionContext&)
        {
            const black::PhysicsSystem* system = black::PhysicsSystem::Get();
            black::PhysicsWorld* world = system && system->Active ? system->Active->World.Get() : nullptr;
            const float dt = FrameClock::GetSeconds();
            if (!world || !(dt > 0.f))
            {
                return;
            }
            // 0x7C409 expands fixture bounds from Linear, before 0xA1852 reads
            // the same motion for the pair. Waiting until 0x77910 misses fast falls.
            const float share = FrameClock::GetShare();
            world->Rescale(dt, share > 1.f);
            if (world != Rest.World)
            {
                Rest = RestCount{ .World = world, .Limit = world->RestLimit, .Written = 0.f, .Steps = {}, .Ticks = 1 };
            }
            else if (world->RestLimit != Rest.Written)
            {
                Rest.Limit = world->RestLimit;
            }
            // The limit is on motion per step, squared.
            world->RestLimit = Rest.Written = Rest.Limit * share * share;
            Rest.Ticks = Rest.Steps.Advance(share);
        }

        /// Consumes the prepared response pool in list order with one host entry per world step.
        ///
        /// @param world Owner of the active body list passed in ECX at 0x75696.
        /// @note The loop at 0x76870 follows Next to the inline sentinel. Each ID indexes
        ///       one 64-byte response, independently of the body's place in the list.
        void IntegrateBodies(GOriginal<black::PhysicsWorld::Solve>&, GPointer<black::PhysicsWorld> world)
        {
            const auto step = BodyIntegrator::Current(*world);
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

        /// Preserve retail contact padding at high frame rates. For longer frames the original
        /// distance cap can discard a collision before the solver sees it.
        /// @param context State at the clamp of the pair's relative displacement.
        void ReachInFrameTime(bjit::hook::InstructionContext& context)
        {
            float& rate = context.GetXMM(1).F32[0];
            const float retail = 1.f / FrameClock::GetRetailSeconds();
            if (rate > 0.f && rate < retail)
                context.Skip();
            rate = retail;
        }

        /// Converts the prediction interval to shorter steps when time advances.
        ///
        /// @param context State with a horizon measured in console steps in XMM0.
        void LookAhead(bjit::hook::InstructionContext& context)
        {
            if (const float share = FrameClock::GetShare(); share > 0.f)
            {
                context.GetXMM(0).F32[0] /= share;
            }
        }
    }

    bool BodyIntegrator::HasFrameTime(const black::PhysicsWorld& world) noexcept
    {
        return Rest.World == &world;
    }

    BodyIntegrator BodyIntegrator::Current(const black::PhysicsWorld& world) noexcept
    {
        if (HasFrameTime(world))
            return { world, FrameClock::GetShare(), Rest.Ticks };
        return { world, 1.f, 1 };
    }

    void StepPhysicsInFrameTime(HookGroup& hooks)
    {
        if (game::Present(game::CodeSearch(*GetRunner().Machine), "coincident collision shapes", std::array{ NoAxis }))
            hooks.HookInstruction(NoAxis.Address, &SeparateOverlap);

        constexpr std::array Sites = { UpdateWorld, BodyDamping, AngularLimit, LinearLimit, CountRest, JointGap, JointReturn, FirstLow, FirstHigh, NextLow, NextHigh, ContactReach, FirstLookAhead, NextLookAhead };
        if (!black::PhysicsWorld::Integrate || !game::Present(game::CodeSearch(*GetRunner().Machine), "the dynamics' step", Sites) || !InstallConstraintSolver(hooks))
        {
            return;
        }
        hooks.HookInstruction(UpdateWorld.Address, &StepWorld);
        hooks.HookFunction(black::PhysicsWorld::Integrate, &IntegrateBodies);
        hooks.HookInstruction(ContactReach.Address, &ReachInFrameTime);
        hooks.HookInstruction(FirstLookAhead.Address, &LookAhead);
        hooks.HookInstruction(NextLookAhead.Address, &LookAhead);
    }

    namespace
    {
        /// Start of the update shared by all fragments.
        ///
        /// @note The update of all shards and debris: push ebp; mov ebp, esp; and esp, -16.
        constexpr game::CodeSite UpdateDebris = { 0x001690D0, "55 8B EC 83 E4 F0 81 EC B4 00 00 00" };
        /// Per-step decrement of remaining life.
        ///
        /// @note A shard's lifetime and its delay, counted in steps: dec word [ebx+0x10A], and dec eax for the
        ///       delay at [ebx+0x108].
        constexpr game::CodeSite ShardLifetime = { 0x00169160, "66 FF 8B 0A 01 00 00 66 83 BB 0A 01" };
        /// Delay decrement preceding the store to EBX+0x108.
        ///
        /// @note The game decrements EAX at 0x1691CF.
        constexpr game::CodeSite ShardDelay = { 0x001691CF, "48 8B FB 81 C6 64 11 01 00 66 89 83" };
        /// Change applied to angular motion.
        ///
        /// @note Its spin per step in XMM1, before the spin's change is added: addss xmm1, [ebx+0xF8].
        constexpr game::CodeSite ShardSpin = { 0x00169368, "F3 0F 58 8B F8 00 00 00 F3 0F 10 83" };
        /// Angle store after applying spin.
        ///
        /// @note Its angle turned by the spin in XMM1, as it is stored: movss [ebx+0xF4], xmm0.
        constexpr game::CodeSite ShardTurn = { 0x001693A2, "F3 0F 11 83 F4 00 00 00 89 54 24 4C" };
        /// Integration of the velocity increment.
        ///
        /// @note Its velocity's and its position's change per step in XMM0, as they are added: addps xmm1, xmm0.
        constexpr game::CodeSite ShardVelocity = { 0x001693ED, "0F 58 C8 0F 29 08 0F 28 00 0F 28 4C" };
        /// Integration of displacement.
        ///
        /// @note The addps at 0x1693FB adds XMM0 to XMM1.
        constexpr game::CodeSite ShardPosition = { 0x001693FB, "0F 58 C8 83 C4 04 0F 29 0A 81 C6 64" };

        /// Offset of the previous angle in a fragment.
        ///
        /// @note ShardTurn writes EBX+0xF4.
        constexpr std::uint32_t ShardAngle = 0xF4;
        /// Remaining lifetime word addressed by ShardLifetime.
        constexpr std::uint32_t ShardLife = 0x10A;

        FrameCounter DebrisSteps;     ///< Fractional clock shared by all fragments in an update.
        std::uint8_t DebrisTicks = 1; ///< Elapsed console intervals for every fragment in this update.

        /// Samples the step count once for all shards.
        void OnUpdateDebris(bjit::hook::InstructionContext&)
        {
            DebrisTicks = DebrisSteps.Advance();
        }

        /// @param context State at the word decrement before the lifetime comparison.
        /// @note The following CMP sets the flags for the expiration branch.
        void StepLifetime(bjit::hook::InstructionContext& context)
        {
            if (DebrisTicks == 1)
                return;
            context.Skip();
            if (DebrisTicks)
            {
                const auto address = context.GetRegister(bjit::guest::Register::EBX) + ShardLife;
                const auto life = bjit::guest::Load<std::uint16_t>(address);
                bjit::guest::Store<std::uint16_t>(address, static_cast<std::uint16_t>(FrameCounter::Remaining(life, DebrisTicks)));
            }
        }

        /// @param context State after a positive 16-bit delay has been zero-extended into EAX.
        void StepDelay(bjit::hook::InstructionContext& context)
        {
            if (DebrisTicks == 1)
                return;
            context.Skip();
            auto& delay = context.GetRegister(bjit::guest::Register::EAX);
            delay = FrameCounter::Remaining(delay, DebrisTicks);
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
        hooks.HookInstruction(ShardLifetime.Address, &StepLifetime);
        hooks.HookInstruction(ShardDelay.Address, &StepDelay);
        hooks.HookInstruction(ShardSpin.Address, &Scale<1>);
        hooks.HookInstruction(ShardTurn.Address, &Turn);
        hooks.HookInstruction(ShardVelocity.Address, &Move);
        hooks.HookInstruction(ShardPosition.Address, &Move);
    }
}
