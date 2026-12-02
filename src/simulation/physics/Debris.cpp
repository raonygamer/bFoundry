#include "Debris.hpp"
#include "../timing/FrameCounter.hpp"
#include <blackout/Context.hpp>
#include <blackout/GuestProbe.hpp>

namespace simulation
{
    namespace
    {
        struct Shard
        {
            static constexpr std::uint32_t UpdateAll = 0x1690D0;
            static constexpr unsigned Lifetime = 0x169160, TestLifetime = 0x169167, Delay = 0x1691CF, StoreDelay = 0x1691D0;
            static constexpr unsigned Spin = 0x169368, Turn = 0x1693A2, Velocity = 0x1693ED, Position = 0x1693FB;
            blackout::Padding<0xF4> BeforeAngle;
            float Angle;
        };

        FrameCounter s_Shards;
        bool s_Tick{};
        blackout::GuestFunction s_Update;

        void update(X86Context* cpu, std::uint8_t* base)
        {
            s_Tick = s_Shards.advance();
            s_Update(cpu, base);
        }
    }

    bool Debris::start(const blackout::ModAPI& api, const blackout::GuestProbes& probes)
    {
        s_Shards = {};
        static constexpr blackout::GuestCondition s_Lifetime = [](X86Context&)
        {
            return s_Tick;
        };
        static constexpr blackout::GuestCondition s_Spin = [](X86Context& cpu)
        {
            cpu.xmm[1].f[0] *= FrameClock::share();
            return true;
        };
        static constexpr blackout::GuestCondition s_Turn = [](X86Context& cpu)
        {
            cpu.xmm[0].f[0] = blackout::GPointer<const Shard>(cpu.ebx)->Angle + cpu.xmm[1].f[0] * FrameClock::share();
            return true;
        };
        static constexpr blackout::GuestCondition s_Move = [](X86Context& cpu)
        {
            const auto share = FrameClock::share();
            for (unsigned i = 0; i < 4; ++i) cpu.xmm[0].f[i] *= share;
            return true;
        };
        return api.registerHook(Shard::UpdateAll, update, &s_Update) &&
               probes.install(api, Shard::Lifetime, s_Lifetime, Shard::TestLifetime) && probes.install(api, Shard::Delay, s_Lifetime, Shard::StoreDelay) &&
               probes.install(api, Shard::Spin, s_Spin) && probes.install(api, Shard::Turn, s_Turn) && probes.install(api, Shard::Velocity, s_Move) && probes.install(api, Shard::Position, s_Move);
    }
}
