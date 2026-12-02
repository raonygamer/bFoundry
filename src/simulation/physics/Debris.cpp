#include "Debris.hpp"
#include "../timing/FrameClock.hpp"
#include <blackout/Context.hpp>
#include <blackout/GuestProbe.hpp>

namespace simulation
{
    namespace
    {
        struct Shard
        {
            static constexpr std::uint32_t UpdateAll = 0x1690D0;
            blackout::Padding<0xF4> BeforeAngle;
            float Angle;
        };

        class FrameCounter
        {
        public:
            bool advance()
            {
                m_Phase += FrameClock::share();
                if (m_Phase < 1.f)
                    return false;
                m_Phase -= 1.f;
                return true;
            }

        private:
            float m_Phase{};
        };

        FrameCounter s_Shards, s_Sound;
        bool s_Tick{};
        blackout::GuestFunction s_Update;

        void update(X86Context* cpu, std::uint8_t* base)
        {
            s_Tick = s_Shards.advance();
            s_Update(cpu, base);
        }
    }

    bool Debris::start(const blackout::ModAPI& api)
    {
        s_Shards = {};
        s_Sound = {};
        static constexpr blackout::GuestProbe s_Lifetime{ [](X86Context&)
        {
            return s_Tick;
        } };
        static constexpr blackout::GuestProbe s_Audio{ [](X86Context&)
        {
            return s_Sound.advance();
        } };
        static constexpr blackout::GuestProbe s_Spin{ [](X86Context& cpu)
        {
            cpu.xmm[1].f[0] *= FrameClock::share();
            return true;
        } };
        static constexpr blackout::GuestProbe s_Turn{ [](X86Context& cpu)
        {
            cpu.xmm[0].f[0] = blackout::GPointer<const Shard>(cpu.ebx)->Angle + cpu.xmm[1].f[0] * FrameClock::share();
            return true;
        } };
        static constexpr blackout::GuestProbe s_Move{ [](X86Context& cpu)
        {
            const auto share = FrameClock::share();
            for (unsigned i = 0; i < 4; ++i) cpu.xmm[0].f[i] *= share;
            return true;
        } };
        return api.registerHook(Shard::UpdateAll, update, &s_Update) &&
               s_Lifetime.publish(api, "ShardTick") && s_Audio.publish(api, "SoundCountdownTick") &&
               s_Spin.publish(api, "ShardSpinGain") && s_Turn.publish(api, "ShardTurn") && s_Move.publish(api, "ShardStep");
    }
}
