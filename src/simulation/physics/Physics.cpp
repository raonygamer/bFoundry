#include "Physics.hpp"
#include "../timing/FrameClock.hpp"
#include "PhysicsWorld.hpp"
#include <blackout/Context.hpp>
#include <blackout/GuestProbe.hpp>
#include <cmath>

namespace simulation
{
    namespace
    {
        struct JointLimits
        {
            blackout::Padding<0x60> BeforeLow;
            Vector3 Low;
            blackout::Padding<0x80 - 0x6C> BeforeHigh;
            Vector3 High;
        };

        static_assert(offsetof(JointLimits, High) == 0x80);

        struct RestCounter
        {
            blackout::GPointer<PhysicsWorld> World;
            float Limit{}, Written{}, Phase{};
            bool Tick{};
        };

        RestCounter s_Rest;

        bool advance(X86Context&)
        {
            const auto system = *PhysicsSystem::Current;
            const auto world = system && system->Active ? system->Active->World : nullptr;
            const auto dt = FrameClock::seconds();
            if (!world || !(dt > 0))
                return true;
            world->rescale(dt);
            const auto share = FrameClock::share();
            if (world != s_Rest.World)
                s_Rest = { world, world->RestLimit };
            else if (world->RestLimit != s_Rest.Written)
                s_Rest.Limit = world->RestLimit;
            world->RestLimit = s_Rest.Written = s_Rest.Limit * share * share;
            s_Rest.Phase += share;
            s_Rest.Tick = s_Rest.Phase >= 1.f;
            if (s_Rest.Tick)
                s_Rest.Phase -= 1.f;
            return true;
        }

        bool damp(X86Context& cpu)
        {
            const auto share = FrameClock::share();
            for (unsigned i = 0; i < 2; ++i)
                if (float& gain = cpu.xmm[i].f[0]; gain > 0)
                    gain = std::pow(gain, share);
            return true;
        }

        bool jointGap(X86Context& cpu)
        {
            const auto share = FrameClock::share();
            for (unsigned i = 0; i < 4; ++i)
            {
                const auto motion = cpu.xmm[2].f[i];
                cpu.xmm[1].f[i] = motion + (cpu.xmm[1].f[i] - motion) * share;
            }
            return true;
        }

        bool jointReturn(X86Context& cpu)
        {
            const blackout::GPointer<JointLimits> limits(cpu.esp);
            const auto share = FrameClock::share();
            for (unsigned i = 0; i < limits->Low.size(); ++i)
            {
                auto& low = limits->Low[i];
                auto& high = limits->High[i];
                const bool locked = low == high;
                if (locked || high < 0)
                    high *= share;
                if (locked || low > 0)
                    low *= share;
            }
            return true;
        }

        template <unsigned Register>
        bool scale(X86Context& cpu)
        {
            cpu.xmm[Register].f[0] *= FrameClock::share();
            return true;
        }
    }

    bool Physics::start(const blackout::ModAPI& api)
    {
        s_Rest = {};
        static constexpr blackout::GuestProbe s_Step{ advance }, s_Damping{ damp }, s_Speed{ scale<1> }, s_Cap{ scale<0> }, s_NextCap{ scale<6> }, s_Gap{ jointGap }, s_Return{ jointReturn };
        static constexpr blackout::GuestProbe s_RestTick{ [](X86Context&)
        {
            return s_Rest.Tick;
        } };
        static constexpr blackout::GuestProbe s_Contact{ [](X86Context& cpu)
        {
            cpu.xmm[1].f[0] = 1.f / FrameClock::retailSeconds();
            return true;
        } };
        static constexpr blackout::GuestProbe s_Ahead{ [](X86Context& cpu)
        {
            if (auto share = FrameClock::share(); share > 0)
                cpu.xmm[0].f[0] /= share;
            return true;
        } };
        return s_Step.publish(api, "PhysicsTime") && s_Damping.publish(api, "BodyDamping") &&
               s_Speed.publish(api, "BodyTopSpeed") && s_RestTick.publish(api, "BodyRestTick") &&
               s_Cap.publish(api, "JointTurnCap") && s_NextCap.publish(api, "JointTurnCapNext") &&
               s_Contact.publish(api, "ContactReach") && s_Ahead.publish(api, "RagdollLookAhead") &&
               s_Gap.publish(api, "JointAnchorGap") && s_Return.publish(api, "JointTurnBack");
    }
}
