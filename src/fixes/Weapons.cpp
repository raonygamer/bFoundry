#include <foundry/fixes/Weapons.hpp>

#include <foundry/Runner.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/black/Weapon.hpp>
#include <foundry/fixes/FrameClock.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Logger.hpp>
#include <foundry/Padding.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string_view>
#include <utility>

namespace foundry::fixes
{
    namespace
    {
        // WeaponInstance::updateFire, the weapon its first argument; the other seven are not
        // known yet. Its returns, ret 0x20, which show it is the function the hook expects.
        using UpdateFire = void(GPointer<black::WeaponInstance>, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t);
        constexpr std::array<game::CodeSite, 5> FireReturns = { {
            { 0x001EF142, "C2 20 00 C7 07 0A 00 00 00 C7 47 0C" },
            { 0x001EF687, "C2 20 00 8B 8F 98 00 00 00 89 48 14" },
            { 0x001EF6DB, "C2 20 00 89 58 14 84 D2 74 35 8B 85" },
            { 0x001EFE1C, "C2 20 00 66 83 78 18 00 0F 8E D4 00" },
            { 0x001F014C, "C2 20 00 90" },
        } };
        // AnimationController::update. Its returns, ret 4, likewise.
        using UpdateAnimation = void(GPointer<black::AnimationController>);
        constexpr std::array<game::CodeSite, 3> AnimateReturns = { {
            { 0x0017B2BC, "C2 04 00 8B F0 BF ? ? ? ? B9 04" },
            { 0x0017B2EB, "C2 04 00 6A 06 68 ? ? ? ? 53 E8" },
            { 0x0017B3B1, "C2 04 00 CC CC CC CC" },
        } };
        // A weapon sound that holds for the seconds in its second stack argument:
        // push ebp; mov ebp, esp; mov ecx, [eax+0x58].
        constexpr game::CodeSite HoldSound = { 0x0013FC20, "55 8B EC 8B 48 58 83 E4 F0 85 C9 74" };
        // The zoom's update, the weapon in ECX and the next magnification in XMM0:
        // mov eax, [0x2D12B8]; mov dl, [eax+0x16A4].
        constexpr game::CodeSite Zoom = { 0x001BB2BA, "A1 ? ? ? ? 8A 90 A4 16 00 00 84" };
        // The recoil's share kept each step in XMM0: mulss xmm0, [ebx+0x4C4].
        constexpr game::CodeSite Recoil = { 0x001E5FB7, "F3 0F 59 83 C4 04 00 00 8B 83 24 03" };
        // The sway's update, the weapon's motion in EAX: movss xmm1, [eax+0xF4]; and its end.
        constexpr game::CodeSite BeginSway = { 0x001E6392, "F3 0F 10 88 F4 00 00 00 F3 0F 10 80" };
        constexpr game::CodeSite EndSway = { 0x001E644A, "89 44 24 1C C7 44 24 14 00 00 00 80" };

        // The weapon's firing animations, which may start while it is ready to fire.
        constexpr std::array<std::string_view, 6> ShotAnimations = { "S_100", "S_110", "S_114", "S_130", "S_170", "S_176" };
        // A firing loop's animation.
        constexpr std::uint32_t LoopAnimation = 3;

        // A shot is a round gone from the primary's magazine, or one from the secondary's
        // reserve.
        struct Discharge
        {
            black::PrimaryFireMode* Primary = nullptr;
            black::SecondaryFireMode* Secondary = nullptr;
            std::uint16_t Rounds = 0;
            std::uint32_t Reserve = 0;

            explicit Discharge(const black::WeaponInstance& weapon) :
                Primary(weapon.Primary.get()),
                Secondary(weapon.Secondary.get()),
                Rounds(weapon.Primary ? weapon.Primary->Rounds : 0),
                Reserve(weapon.Secondary ? weapon.Secondary->Reserve : 0)
            {
            }

            bool occurred(const black::WeaponInstance& weapon) const
            {
                return (Primary && Primary == weapon.Primary.get() && Primary->Rounds + 1 == Rounds) || (Secondary && Secondary == weapon.Secondary.get() && Reserve != 0 && Secondary->Reserve == Reserve - 1);
            }
        };

        struct Fire
        {
            black::WeaponInstance* Weapon = nullptr;
            float Wait = 0.f;
            float Delta = 0.f;
            // The local player's weapon in hand.
            std::optional<Discharge> Shot;
        };

        std::mutex s_EventsMutex;
        WeaponEvents* s_Events = nullptr;

        struct Animation
        {
            black::AnimationController* Controller = nullptr;
            black::AnimationClip* Clip = nullptr;
            black::AnimationClip* Previous = nullptr;
            std::int16_t Slot = 0;
        };

        struct Sway
        {
            black::WeaponMotion* Motion = nullptr;
            std::array<float, 2> Gains = {};
        };

        thread_local Sway s_Sway;
        // Whether the local player's weapon went back to idle within a console step of a
        // shot, which then may not fire again before its wait is over.
        std::atomic<bool> s_IdleEarly = false;

        bool local(const black::Character* player)
        {
            const black::World* world = black::World::get();
            return world && player && player == &world->Local;
        }

        // Whether weapon is the local player's, in hand.
        bool inHand(const black::WeaponInstance& weapon)
        {
            const black::Character* owner = weapon.Owner ? weapon.Owner.get() : nullptr;
            return local(owner) && owner->Weapon.get() == &weapon;
        }

        Fire startFire(GPointer<black::WeaponInstance> weapon)
        {
            const black::World* world = black::World::get();
            if (!weapon || !world)
            {
                return {};
            }
            Fire fire = { weapon.get(), weapon->Wait, world->Timer.Delta, std::nullopt };
            if (inHand(*weapon))
            {
                fire.Shot.emplace(*weapon);
            }
            return fire;
        }

        void finishFire(const Fire& fire)
        {
            black::WeaponInstance* weapon = fire.Weapon;
            if (!weapon)
            {
                return;
            }
            if (fire.Shot && fire.Shot->occurred(*weapon))
            {
                std::scoped_lock lock(s_EventsMutex);
                if (s_Events)
                {
                    s_Events->shot(*weapon, weapon->Wait);
                }
            }
            if (black::Character* owner = weapon->Owner.get(); weapon->Owner && local(owner))
            {
                if (weapon->State != 1 || weapon->Wait != fire.Wait)
                {
                    s_IdleEarly.store(false, std::memory_order_relaxed);
                }
                else if (s_IdleEarly.load(std::memory_order_relaxed))
                {
                    owner->FireRequest = 0;
                }
            }
            if (weapon->Wait != fire.Wait)
            {
                const float rest = fire.Wait <= 0.f && fire.Wait > -fire.Delta ? fire.Wait : -fire.Delta;
                weapon->Wait = FrameClock::wholeFrames(weapon->Wait, rest);
            }
        }

        bool isShot(const char (&name)[13])
        {
            const std::string_view clip(name, std::find(name, name + sizeof(name), '\0'));
            return std::ranges::any_of(ShotAnimations, [clip](std::string_view suffix)
            {
                return clip.ends_with(suffix);
            });
        }

        Animation startAnimation(GPointer<black::AnimationController> controller)
        {
            if (controller && controller->Owner && local(controller->Owner.get()) && controller->Clip)
            {
                return { controller.get(), controller->Clip.get(), controller->Previous ? controller->Previous.get() : nullptr, controller->Clip->FadeSlot };
            }
            return {};
        }

        // A new animation started within a console step: an idle one holds the trigger
        // until the weapon may fire again, and the firing loop it replaces fades out.
        void finishAnimation(const Animation& animation)
        {
            if (!animation.Controller || animation.Clip->FadeSlot == animation.Slot || FrameClock::share() >= 1.f)
            {
                return;
            }
            const black::WeaponInstance* weapon = animation.Controller->Owner->Weapon ? animation.Controller->Owner->Weapon.get() : nullptr;
            if (weapon && weapon->State == 1 && !isShot(animation.Controller->Name))
            {
                s_IdleEarly.store(true, std::memory_order_relaxed);
            }
            const black::AnimationClip* previous = animation.Previous;
            if (previous && previous->Type == LoopAnimation && previous->Hash == black::AnimationClip::FireLoop && animation.Slot >= 0 &&
                static_cast<std::size_t>(animation.Slot) < animation.Clip->Fades.size() && animation.Clip->Fades[animation.Slot].Active)
            {
                animation.Clip->Fades[animation.Slot].Mode = 2;
            }
        }

        // The sound's stack at its entry: the return address, then its arguments.
        struct HoldSoundFrame
        {
            Padding<8> Unknown0;
            float Seconds;
        };

        static_assert(offsetof(HoldSoundFrame, Seconds) == 8);

        void holdSound(bjit::hook::InstructionContext& context)
        {
            const black::World* world = black::World::get();
            if (!world)
            {
                return;
            }
            float& seconds = bjit::guest::ToPointer<HoldSoundFrame>(context.GetRegister(bjit::guest::Register::ESP))->Seconds;
            seconds = FrameClock::wholeFrames(seconds, world->Timer.Delta);
        }

        void zoom(bjit::hook::InstructionContext& context)
        {
            auto* weapon = bjit::guest::ToPointer<black::WeaponInstance>(context.GetRegister(bjit::guest::Register::ECX));
            const black::Character* owner = weapon->Owner ? weapon->Owner.get() : nullptr;
            const float old = owner ? owner->Zoom : 0.f;
            float& next = context.GetXMM(0).F32[0];
            if (!(old > 0.f))
            {
                return;
            }
            const float share = FrameClock::share();
            if (next != old)
            {
                next = !weapon->Aiming && old > 1.f ? 1.f + (old - 1.f) * std::pow((next - 1.f) / (old - 1.f), share) : old * std::pow(next / old, share);
            }
            if (inHand(*weapon))
            {
                std::scoped_lock lock(s_EventsMutex);
                if (s_Events)
                {
                    s_Events->zoom(*weapon, old, next, share);
                }
            }
        }

        void recoil(bjit::hook::InstructionContext& context)
        {
            float& kept = context.GetXMM(0).F32[0];
            kept = std::pow(kept, FrameClock::share());
        }

        void beginSway(bjit::hook::InstructionContext& context)
        {
            auto* motion = bjit::guest::ToPointer<black::WeaponMotion>(context.GetRegister(bjit::guest::Register::EAX));
            s_Sway = { motion, motion->Sway };
            const float share = FrameClock::share();
            for (float& gain : motion->Sway)
            {
                gain = 1.f - std::pow(1.f - gain, share);
            }
        }

        void endSway(bjit::hook::InstructionContext&)
        {
            if (const Sway sway = std::exchange(s_Sway, {}); sway.Motion)
            {
                sway.Motion->Sway = sway.Gains;
            }
        }

        // A reload's blur, set in the player's animation update with the clip in ECX and
        // its frames times the game's step in XMM0: movss xmm1, [0x295C6C]; xorps xmm2, xmm2.
        constexpr game::CodeSite ReloadBlur = { 0x0017B31C, "F3 0F 10 0D ? ? ? ? 0F 57 D2 F3 0F 59 C1" };

        // The blur holds for the clip's frames at the console's frame rate, not this frame's.
        void holdReloadBlur(bjit::hook::InstructionContext& context)
        {
            const auto* clip = bjit::guest::ToPointer<const black::AnimationClip>(context.GetRegister(bjit::guest::Register::ECX));
            context.GetXMM(0).F32[0] = clip->Frames * FrameClock::retailSeconds();
        }
    }

    void timeWeaponsInFrameTime(HookGroup& hooks)
    {
        if (!black::WeaponInstance::updateFire || !black::AnimationController::update)
        {
            Logger::warn("fixes: weapon timing disabled: updates not found");
            return;
        }
        constexpr std::array Sites = { FireReturns[0], FireReturns[1], FireReturns[2], FireReturns[3], FireReturns[4], AnimateReturns[0], AnimateReturns[1], AnimateReturns[2], HoldSound, Zoom, Recoil, BeginSway, EndSway, ReloadBlur };
        if (!game::present(game::CodeSearch(*runner().Recompiler), "weapons' timing", Sites))
        {
            return;
        }
        // Where the update does not return, the hook ends with it, and nothing is finished.
        hooks.hookFunction(black::WeaponInstance::updateFire, [](GOriginal<UpdateFire>& original, GPointer<black::WeaponInstance> weapon, auto... rest)
        {
            const Fire fire = startFire(weapon);
            original(weapon, rest...);
            finishFire(fire);
        });
        hooks.hookFunction(black::AnimationController::update, [](GOriginal<UpdateAnimation>& original, GPointer<black::AnimationController> controller)
        {
            const Animation animation = startAnimation(controller);
            original(controller);
            finishAnimation(animation);
        });
        hooks.hookInstruction(HoldSound.Address, &holdSound);
        hooks.hookInstruction(Zoom.Address, &zoom);
        hooks.hookInstruction(Recoil.Address, &recoil);
        hooks.hookInstruction(BeginSway.Address, &beginSway);
        hooks.hookInstruction(EndSway.Address, &endSway);
        hooks.hookInstruction(ReloadBlur.Address, &holdReloadBlur);
    }

    namespace
    {
        // The player's movement, its speed per step in XMM1: comiss xmm1, xmm0.
        constexpr game::CodeSite Movement = { 0x001CC672, "0F 2F C8 0F 57 D2 76 10 8D 4C 24 1C" };

        void move(bjit::hook::InstructionContext& context)
        {
            context.GetXMM(1).F32[0] *= FrameClock::share();
        }
    }

    void movePlayerInFrameTime(HookGroup& hooks)
    {
        constexpr std::array Sites = { Movement };
        if (game::present(game::CodeSearch(*runner().Recompiler), "the player's movement", Sites))
        {
            hooks.hookInstruction(Movement.Address, &move);
        }
    }

    void setWeaponEvents(WeaponEvents* events)
    {
        std::scoped_lock lock(s_EventsMutex);
        s_Events = events;
    }
}
