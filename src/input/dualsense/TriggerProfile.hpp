#pragma once

#include <brunner/Input.hpp>

#include <array>
#include <cstdint>
#include <iterator>
#include <string_view>

namespace blackout::input
{
    // How the aim trigger resists its pull.
    enum class AimMode
    {
        Linear,
        Detent,
        Constant,
        Off
    };

    // What the fire trigger does as the weapon fires.
    enum class FireMode
    {
        Kick,
        Vibration,
        Resistance,
        Off
    };

    struct TriggerProfile
    {
        // Strengths in percent, and the pulse of a shot in percent of the weapon's interval
        // between shots.
        std::int32_t Aim = 0;
        std::int32_t Fire = 0;
        std::int32_t Recoil = 0;
        std::int32_t Duration = 0;
        // Where the triggers act, in percent of their travel.
        std::int32_t AimPoint = 0;
        std::int32_t FirePoint = 0;
        AimMode AimShape = AimMode::Linear;
        FireMode FireShape = FireMode::Kick;
        // A pull counts only once the trigger reaches its resistance.
        bool FollowResistance = true;
        // A kick reaches past the fire point.
        bool CrossBreak = true;
    };

    struct Weapon
    {
        std::string_view Key;
        std::string_view Label;
        TriggerProfile Defaults;
    };

    // The WA2000's, whose scope zooms in two steps.
    constexpr std::int32_t WA2000 = 2;

    // In the order the game numbers its weapons, as the weapon constructor at 0x1C9FAF does.
    constexpr Weapon Weapons[] = {
        { "dc3_elite", "DC3 ELITE", { 12, 30, 55, 35, 12, 34 } },
        { "spas12", "SPAS 12", { 22, 62, 95, 14, 22, 62 } },
        { "wa2000", "WA2000", { 85, 48, 90, 7, 10, 45, AimMode::Detent } },
        { "uzi", "UZI", { 9, 18, 45, 55, 10, 25 } },
        { "g36c", "G36C", { 14, 30, 58, 48, 16, 39 } },
        { "ak47", "AK 47", { 18, 42, 72, 48, 18, 51 } },
        { "rpg", "RPG", { 28, 70, 100, 9, 25, 76 } },
        { "m203", "M203", { 21, 48, 82, 42, 20, 61 } },
        { "mac10_elite", "MAC10 ELITE", { 8, 15, 48, 50, 10, 24 } },
        { "p90", "P90", { 10, 20, 42, 55, 12, 32 } },
        { "m249", "M249", { 26, 50, 80, 60, 22, 56 } },
        { "magnum", "MAGNUM", { 17, 60, 92, 30, 18, 63 } },
        { "m16", "M16", { 14, 32, 56, 45, 16, 40 } },
        { "remington870", "REMINGTON 870", { 24, 65, 100, 12, 24, 68 } },
        { "glock", "GLOCK", { 9, 24, 44, 28, 10, 28 } },
        { "mp5", "MP5", { 10, 22, 48, 50, 12, 35 } },
        { "m16a2", "M16 A2", { 15, 36, 63, 45, 16, 43 } },
    };
    constexpr std::size_t WeaponCount = std::size(Weapons);

    // The aim trigger's pull, from 0 to 1, or -1 where no trigger aims; and whether it aims.
    struct AimPressure
    {
        float Zoom = -1.f;
        bool Pressed = false;
    };

    // A trigger as the HUD shows it: how far it is pulled, where it acts, whether it is
    // pressed or kicks, and its resistance over its ten zones of travel.
    struct TriggerGauge
    {
        float Travel = 0.f;
        float Actuation = -1.f;
        bool Pressed = false;
        bool Kickback = false;
        std::array<float, 10> Resistance = {};
    };

    using TriggerGauges = std::array<TriggerGauge, 2>;

    // A controller's report as the triggers see it.
    struct GamepadSample
    {
        std::uint32_t Port = 0;
        brunner::ControllerInfo Device;
        bool Connected = false;
        // A button or trigger is held.
        bool Active = false;
        // The game is in play, rather than in a menu.
        bool Gameplay = false;
        // Which button each of the game's actions reads.
        std::string_view Bindings;
    };
}
