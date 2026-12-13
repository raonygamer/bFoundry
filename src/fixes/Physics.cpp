#include <foundry/fixes/Physics.hpp>

#include <foundry/Runner.hpp>
#include <foundry/black/Physics.hpp>
#include <foundry/fixes/FrameClock.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Padding.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>

namespace foundry::fixes
{
    namespace
    {
        // The dynamics' step, with the world's update about to run: mov ecx, [edi+0x354].
        constexpr game::CodeSite UpdateWorld = { 0x001F11CD, "8B 8F 54 03 00 00 8B 11 8D 77 30 FF" };
        // A body's damping, its linear and angular gains in XMM0 and XMM1:
        // movss [esp+0xC], xmm1.
        constexpr game::CodeSite BodyDamping = { 0x00077D9B, "F3 0F 11 4C 24 0C 8D 54 24 0C F3 0F" };
        // The body's linear and angular speed limits, each in XMM1 before it is squared:
        // mulss xmm1, xmm1.
        constexpr game::CodeSite LinearLimit = { 0x00077DFF, "F3 0F 59 C9 0F 2F C1 0F 28 E0 76 37" };
        constexpr game::CodeSite AngularLimit = { 0x00077E74, "F3 0F 59 C9 0F 2F C1 0F 28 E8 76 37" };
        // The body's count toward rest, under the rest limit: inc dword [esi+0xAC].
        constexpr game::CodeSite CountRest = { 0x00077EE9, "FF 86 AC 00 00 00 8B 80 8C 03 00 00" };
        // A joint's correction of the gap between its bodies, the gap in XMM1 and the
        // bodies' motion in XMM2: movaps xmm3, [esp+0x1F8].
        constexpr game::CodeSite JointGap = { 0x00078B0F, "0F 28 9C 24 F8 01 00 00 0F 28 C1 0F" };
        // A joint's limits on the stack, low at ESP+0x60 and high at ESP+0x80, before it
        // returns its bodies within them: movaps xmm0, [ebx+0xA0].
        constexpr game::CodeSite JointReturn = { 0x00079327, "0F 28 83 A0 00 00 00 8B 4C 24 2C 0F" };
        // The first and later axes' low and high corrections, in XMM0 and XMM6, as they
        // are stored: movss [esp+0x70], and [esp+0x74].
        constexpr game::CodeSite FirstLow = { 0x0007941E, "F3 0F 11 44 24 70 F3 0F 10 46 24 F3" };
        constexpr game::CodeSite FirstHigh = { 0x00079429, "F3 0F 11 44 24 74 F3 0F 11 44 24 78" };
        constexpr game::CodeSite NextLow = { 0x00079464, "F3 0F 11 74 24 70 F3 0F 10 76 24 F3" };
        constexpr game::CodeSite NextHigh = { 0x0007946F, "F3 0F 11 74 24 74 F3 0F 11 74 24 78" };
        // A contact's reach, the steps a second in XMM1: lea edx, [esp+0x20].
        constexpr game::CodeSite ContactReach = { 0x000A18A5, "8D 54 24 20 F3 0F 11 02 8D 88 60 03" };
        // A moving body's look ahead, in steps in XMM0: comiss xmm0, [constant], and
        // lea edx, [esp+0x40] for the next.
        constexpr game::CodeSite FirstLookAhead = { 0x000E054A, "0F 2F 05 ? ? ? ? 0F C6 D2 24 0F" };
        constexpr game::CodeSite NextLookAhead = { 0x000E056D, "8D 54 24 40 52 6A 01 6A 00 F3 0F 11" };

        // The world's rest limit as the game set it, and whether this step counts toward
        // rest at the console's rate.
        struct RestCount
        {
            black::PhysicsWorld* World = nullptr;
            float Limit = 0.f;
            float Written = 0.f;
            FrameCounter Steps;
            bool Counts = true;
        };

        RestCount Rest;

        void StepWorld(bjit::hook::InstructionContext&)
        {
            const black::PhysicsSystem* system = black::PhysicsSystem::Get();
            black::PhysicsWorld* world = system && system->Active ? system->Active->World.Get() : nullptr;
            const float dt = FrameClock::GetSeconds();
            if (!world || !(dt > 0.f))
            {
                return;
            }
            world->Rescale(dt);
            if (world != Rest.World)
            {
                Rest = RestCount{ .World = world, .Limit = world->RestLimit, .Written = 0.f, .Steps = {}, .Counts = true };
            }
            else if (world->RestLimit != Rest.Written)
            {
                Rest.Limit = world->RestLimit;
            }
            // The limit is on motion per step, squared.
            const float share = FrameClock::GetShare();
            world->RestLimit = Rest.Written = Rest.Limit * share * share;
            Rest.Counts = Rest.Steps.Advance();
        }

        // Between console steps, the count stays where it was. The flags the increment
        // leaves are set again before they are read.
        void OnCountRest(bjit::hook::InstructionContext& context)
        {
            if (!Rest.Counts)
            {
                context.Skip();
            }
        }

        void Damp(bjit::hook::InstructionContext& context)
        {
            const float share = FrameClock::GetShare();
            for (std::uint32_t xmm : { 0u, 1u })
            {
                float& gain = context.GetXMM(xmm).F32[0];
                if (gain > 0.f)
                {
                    gain = std::pow(gain, share);
                }
            }
        }

        template <std::uint32_t XMM>
        void Scale(bjit::hook::InstructionContext& context)
        {
            context.GetXMM(XMM).F32[0] *= FrameClock::GetShare();
        }

        void CloseGap(bjit::hook::InstructionContext& context)
        {
            const float share = FrameClock::GetShare();
            for (int i = 0; i < 4; i++)
            {
                const float motion = context.GetXMM(2).F32[i];
                float& gap = context.GetXMM(1).F32[i];
                gap = motion + (gap - motion) * share;
            }
        }

        // The joint's return's stack there: the joint's limits, low and high.
        struct LimitsFrame
        {
            Padding<0x60> Unknown0;
            black::Vector3 Low;
            Padding<0x80 - 0x6C> Unknown6C;
            black::Vector3 High;
        };

        static_assert(offsetof(LimitsFrame, Low) == 0x60 && offsetof(LimitsFrame, High) == 0x80);

        void ReturnWithinLimits(bjit::hook::InstructionContext& context)
        {
            LimitsFrame& frame = *bjit::guest::ToPointer<LimitsFrame>(context.GetRegister(bjit::guest::Register::ESP));
            black::Vector3* const low = &frame.Low;
            black::Vector3* const high = &frame.High;
            const float share = FrameClock::GetShare();
            for (std::size_t axis = 0; axis < low->size(); axis++)
            {
                const bool locked = (*low)[axis] == (*high)[axis];
                if (locked || (*high)[axis] < 0.f)
                {
                    (*high)[axis] *= share;
                }
                if (locked || (*low)[axis] > 0.f)
                {
                    (*low)[axis] *= share;
                }
            }
        }

        void ReachInConsoleSteps(bjit::hook::InstructionContext& context)
        {
            context.GetXMM(1).F32[0] = 1.f / FrameClock::GetRetailSeconds();
        }

        void LookAhead(bjit::hook::InstructionContext& context)
        {
            if (const float share = FrameClock::GetShare(); share > 0.f)
            {
                context.GetXMM(0).F32[0] /= share;
            }
        }
    }

    void StepPhysicsInFrameTime(HookGroup& hooks)
    {
        constexpr std::array Sites = { UpdateWorld, BodyDamping, LinearLimit, AngularLimit, CountRest, JointGap, JointReturn, FirstLow, FirstHigh, NextLow, NextHigh, ContactReach, FirstLookAhead, NextLookAhead };
        if (!game::Present(game::CodeSearch(*GetRunner().Machine), "the dynamics' step", Sites))
        {
            return;
        }
        hooks.HookInstruction(UpdateWorld.Address, &StepWorld);
        hooks.HookInstruction(BodyDamping.Address, &Damp);
        hooks.HookInstruction(LinearLimit.Address, &Scale<1>);
        hooks.HookInstruction(AngularLimit.Address, &Scale<1>);
        hooks.HookInstruction(CountRest.Address, &OnCountRest);
        hooks.HookInstruction(JointGap.Address, &CloseGap);
        hooks.HookInstruction(JointReturn.Address, &ReturnWithinLimits);
        hooks.HookInstruction(FirstLow.Address, &Scale<0>);
        hooks.HookInstruction(FirstHigh.Address, &Scale<0>);
        hooks.HookInstruction(NextLow.Address, &Scale<6>);
        hooks.HookInstruction(NextHigh.Address, &Scale<6>);
        hooks.HookInstruction(ContactReach.Address, &ReachInConsoleSteps);
        hooks.HookInstruction(FirstLookAhead.Address, &LookAhead);
        hooks.HookInstruction(NextLookAhead.Address, &LookAhead);
    }

    namespace
    {
        // The update of all shards and debris: push ebp; mov ebp, esp; and esp, -16.
        constexpr game::CodeSite UpdateDebris = { 0x001690D0, "55 8B EC 83 E4 F0 81 EC B4 00 00 00" };
        // A shard's lifetime and its delay, counted in steps: dec word [ebx+0x10A], and
        // dec eax for the delay at [ebx+0x108].
        constexpr game::CodeSite ShardLifetime = { 0x00169160, "66 FF 8B 0A 01 00 00 66 83 BB 0A 01" };
        constexpr game::CodeSite ShardDelay = { 0x001691CF, "48 8B FB 81 C6 64 11 01 00 66 89 83" };
        // Its spin per step in XMM1, before the spin's change is added: addss xmm1,
        // [ebx+0xF8].
        constexpr game::CodeSite ShardSpin = { 0x00169368, "F3 0F 58 8B F8 00 00 00 F3 0F 10 83" };
        // Its angle turned by the spin in XMM1, as it is stored: movss [ebx+0xF4], xmm0.
        constexpr game::CodeSite ShardTurn = { 0x001693A2, "F3 0F 11 83 F4 00 00 00 89 54 24 4C" };
        // Its velocity's and its position's change per step in XMM0, as they are added:
        // addps xmm1, xmm0.
        constexpr game::CodeSite ShardVelocity = { 0x001693ED, "0F 58 C8 0F 29 08 0F 28 00 0F 28 4C" };
        constexpr game::CodeSite ShardPosition = { 0x001693FB, "0F 58 C8 83 C4 04 0F 29 0A 81 C6 64" };

        // The shard's angle, which the turn adds to.
        constexpr std::uint32_t ShardAngle = 0xF4;

        FrameCounter DebrisSteps;
        bool DebrisCounts = true;

        void OnUpdateDebris(bjit::hook::InstructionContext&)
        {
            DebrisCounts = DebrisSteps.Advance();
        }

        // Between console steps, the counts stay where they were. The flags the decrements
        // leave are set again before they are read.
        void HoldCount(bjit::hook::InstructionContext& context)
        {
            if (!DebrisCounts)
            {
                context.Skip();
            }
        }

        void Turn(bjit::hook::InstructionContext& context)
        {
            const float angle = bjit::guest::Load<float>(context.GetRegister(bjit::guest::Register::EBX) + ShardAngle);
            context.GetXMM(0).F32[0] = angle + context.GetXMM(1).F32[0] * FrameClock::GetShare();
        }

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
