#include "WeaponTiming.hpp"
#include "../timing/FrameClock.hpp"
#include "WeaponDischarge.hpp"
#include "WeaponLayouts.hpp"
#include <algorithm>
#include <blackout/Context.hpp>
#include <blackout/GuestProbe.hpp>
#include <blackout/PointerInput.hpp>
#include <blackout/ServiceRef.hpp>
#include <cmath>
#include <optional>
#include <string_view>

namespace simulation
{
    namespace
    {
        struct WeaponRoutines
        {
            static constexpr std::uint32_t Fire = 0x1EEFD0, Animate = 0x17B130, HoldSound = 0x13FC20, Zoom = 0x1BB2BA;
        };

        template <class T>
        struct Argument
        {
            std::uint32_t ReturnAddress;
            blackout::GPointer<T> Value;
        };

        struct SoundArguments
        {
            std::uint32_t ReturnAddress, Sound;
            float Duration;
        };

        const blackout::WeaponEvents* s_Events{};
        const blackout::PointerInput* s_Input{};
        blackout::GuestFunction s_Fire, s_Animate, s_Sound, s_Zoom;
        bool s_IdleEarly{};
        thread_local blackout::GPointer<WeaponMotion> s_Motion;
        thread_local std::array<float, 2> s_OriginalSway;

        bool local(blackout::GPointer<Player> owner)
        {
            const auto world = *PlayerWorld::Current;
            return world && owner && owner.resolve() == &world->Local;
        }

        void zoom(X86Context* cpu, std::uint8_t* base)
        {
            const blackout::GPointer<retail::WeaponInstance> weapon(cpu->ecx);
            const blackout::GPointer<Player> owner(weapon->Owner);
            const float old = owner->Zoom;
            if (!(old > 0))
                return s_Zoom(cpu, base);
            const auto share = FrameClock::share();
            auto& next = cpu->xmm[0].f[0];
            if (next != old)
                next = !weapon->Aiming && old > 1.f ? 1.f + (old - 1.f) * std::pow((next - 1.f) / (old - 1.f), share) : old * std::pow(next / old, share);
            if (local(owner) && owner->Weapon == weapon)
                s_Events->zoom(weapon.address(), old, next, share, s_Input->keyboardActive());
            s_Zoom(cpu, base);
        }

        bool beginSway(X86Context& cpu)
        {
            s_Motion = blackout::GPointer<WeaponMotion>(cpu.eax);
            s_OriginalSway = s_Motion->Sway;
            const auto share = FrameClock::share();
            for (auto& gain : s_Motion->Sway)
                gain = 1.f - std::pow(1.f - gain, share);
            return true;
        }

        bool endSway(X86Context&)
        {
            if (s_Motion)
            {
                s_Motion->Sway = s_OriginalSway;
                s_Motion = nullptr;
            }
            return true;
        }

        void fire(X86Context* cpu, std::uint8_t* base)
        {
            const auto weapon = blackout::GPointer<Argument<retail::WeaponInstance>>(cpu->esp)->Value;
            const auto previous = weapon->Wait;
            const auto delta = (*GameTimer::World)->Delta;
            const blackout::GPointer<Player> owner(weapon->Owner);
            std::optional<WeaponDischarge> discharge;
            if (local(owner) && owner->Weapon == weapon)
                discharge.emplace(*weapon);
            s_Fire(cpu, base);
            if (discharge && discharge->occurred(*weapon))
                s_Events->shot(weapon.address(), weapon->Wait);
            const blackout::GPointer<Player> current(weapon->Owner);
            if (local(current))
            {
                if (weapon->State != 1 || weapon->Wait != previous)
                    s_IdleEarly = false;
                else if (s_IdleEarly)
                    current->FireRequest = 0;
            }
            if (weapon->Wait != previous)
                weapon->Wait = FrameClock::wholeFrames(weapon->Wait, previous <= 0 && previous > -delta ? previous : -delta);
        }

        bool isShot(const char (&name)[13])
        {
            constexpr std::string_view names[]{ "S_100", "S_110", "S_114", "S_130", "S_170", "S_176" };
            const std::string_view clip(name, std::find(name, name + sizeof(name), '\0') - name);
            return std::ranges::any_of(names, [clip](auto suffix)
            {
                return clip.ends_with(suffix);
            });
        }

        void animate(X86Context* cpu, std::uint8_t* base)
        {
            const auto controller = blackout::GPointer<Argument<AnimationController>>(cpu->esp)->Value;
            const auto previous = controller->Previous;
            const auto clip = controller->Clip;
            if (!local(controller->Owner) || !clip)
                return s_Animate(cpu, base);
            const auto slot = clip->FadeSlot;
            s_Animate(cpu, base);
            if (clip->FadeSlot == slot || FrameClock::share() >= 1.f)
                return;
            const auto weapon = controller->Owner->Weapon;
            if (weapon && weapon->State == 1 && !isShot(controller->Name))
                s_IdleEarly = true;
            constexpr std::uint32_t fireLoop = 0x6D9D2AC0;
            if (previous && previous->Type == 3 && previous->Hash == fireLoop && slot >= 0 && static_cast<std::size_t>(slot) < clip->Fades.size() && clip->Fades[slot].Active)
                clip->Fades[slot].Mode = 2;
        }

        void holdSound(X86Context* cpu, std::uint8_t* base)
        {
            auto& duration = blackout::GPointer<SoundArguments>(cpu->esp)->Duration;
            duration = FrameClock::wholeFrames(duration, (*GameTimer::World)->Delta);
            s_Sound(cpu, base);
        }
    }

    bool WeaponTiming::start(const blackout::ModAPI& api, const blackout::WeaponEvents& events)
    {
        blackout::ServiceRef<blackout::PointerInput> pointer(api, blackout::PointerInputService);
        if (!pointer)
            return false;
        s_Input = &*pointer;
        s_Events = &events;
        s_IdleEarly = false;
        static constexpr blackout::GuestProbe s_Begin{ beginSway }, s_End{ endSway };
        static constexpr blackout::GuestProbe s_Recoil{ [](X86Context& cpu)
        {
            auto& keep = cpu.xmm[0].f[0];
            keep = std::pow(keep, FrameClock::share());
            return true;
        } };
        return api.registerHook(WeaponRoutines::Fire, fire, &s_Fire) && api.registerHook(WeaponRoutines::Animate, animate, &s_Animate) && api.registerHook(WeaponRoutines::HoldSound, holdSound, &s_Sound) &&
               api.registerHook(WeaponRoutines::Zoom, zoom, &s_Zoom) && s_Begin.publish(api, "SwayBegin") && s_End.publish(api, "SwayEnd") && s_Recoil.publish(api, "RecoilDecay");
    }
}
