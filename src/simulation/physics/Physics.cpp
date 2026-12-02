#include "Physics.hpp"
#include "../RetailStep.hpp"
#include "../timing/FrameClock.hpp"
#include "PhysicsWorld.hpp"
#include <blackout/Context.hpp>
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

        // US retail dynamics and joint solver instruction boundaries.
        struct SolverSteps
        {
            using UpdateWorld = RetailStep<0x1F11CD>;
            using BodyDamping = RetailStep<0x77D9B>;
            using LinearLimit = RetailStep<0x77DFF>;
            using AngularLimit = RetailStep<0x77E74>;
            using JointGap = RetailStep<0x78B0F>;
            using JointReturn = RetailStep<0x79327>;
            using FirstLow = RetailStep<0x7941E>;
            using FirstHigh = RetailStep<0x79429>;
            using NextLow = RetailStep<0x79464>;
            using NextHigh = RetailStep<0x7946F>;
            using ContactReach = RetailStep<0xA18A5>;
            using FirstLookAhead = RetailStep<0xE054A>;
            using NextLookAhead = RetailStep<0xE056D>;
            static constexpr unsigned IncrementRest = 0x77EE9, CheckRest = 0x77EEF;
        };

        blackout::GuestFunction s_IncrementRest{}, s_CheckRest{};
        RestCounter s_Rest;

        void advance(X86Context&)
        {
            const auto system = *PhysicsSystem::Current;
            const auto world = system && system->Active ? system->Active->World : nullptr;
            const auto dt = FrameClock::seconds();
            if (!world || !(dt > 0))
                return;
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
        }

        void damp(X86Context& cpu)
        {
            const auto share = FrameClock::share();
            for (unsigned i = 0; i < 2; ++i)
                if (float& gain = cpu.xmm[i].f[0]; gain > 0)
                    gain = std::pow(gain, share);
        }

        void jointGap(X86Context& cpu)
        {
            const auto share = FrameClock::share();
            for (unsigned i = 0; i < 4; ++i)
            {
                const auto motion = cpu.xmm[2].f[i];
                cpu.xmm[1].f[i] = motion + (cpu.xmm[1].f[i] - motion) * share;
            }
        }

        void jointReturn(X86Context& cpu)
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
        }

        template <unsigned Register>
        void scale(X86Context& cpu)
        {
            cpu.xmm[Register].f[0] *= FrameClock::share();
        }

        void contactReach(X86Context& cpu)
        {
            cpu.xmm[1].f[0] = 1.f / FrameClock::retailSeconds();
        }

        void lookAhead(X86Context& cpu)
        {
            if (const auto share = FrameClock::share(); share > 0)
                cpu.xmm[0].f[0] /= share;
        }

        void rest(X86Context* cpu, std::uint8_t* base)
        {
            (s_Rest.Tick ? s_IncrementRest : s_CheckRest)(cpu, base);
        }
    }

    bool Physics::start(const blackout::ModAPI& api)
    {
        s_Rest = {};
        s_CheckRest = api.resolveFunction(SolverSteps::CheckRest);
        return s_CheckRest && api.registerHook(SolverSteps::IncrementRest, rest, &s_IncrementRest) &&
               SolverSteps::UpdateWorld::install<advance>(api) && SolverSteps::BodyDamping::install<damp>(api) &&
               SolverSteps::LinearLimit::install<scale<1>>(api) && SolverSteps::AngularLimit::install<scale<1>>(api) &&
               SolverSteps::JointGap::install<jointGap>(api) && SolverSteps::JointReturn::install<jointReturn>(api) &&
               SolverSteps::FirstLow::install<scale<0>>(api) && SolverSteps::FirstHigh::install<scale<0>>(api) &&
               SolverSteps::NextLow::install<scale<6>>(api) && SolverSteps::NextHigh::install<scale<6>>(api) &&
               SolverSteps::ContactReach::install<contactReach>(api) && SolverSteps::FirstLookAhead::install<lookAhead>(api) &&
               SolverSteps::NextLookAhead::install<lookAhead>(api);
    }
}
