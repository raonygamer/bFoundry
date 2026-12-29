#pragma once

#include <foundry/host/Input.hpp>

#include <array>
#include <cstdint>
#include <iterator>
#include <string_view>

namespace foundry::input
{
    /// How the aim trigger resists its pull.
    enum class AimMode
    {
        Linear,   ///< Increase force with travel.
        Detent,   ///< Emphasize the middle zone for staged zoom.
        Constant, ///< Apply a uniform wall beyond the threshold.
        Off       ///< Disable resistance on the aim control.
    };

    /// What the fire trigger does as the weapon fires.
    enum class FireMode
    {
        Kick,       ///< Apply a short force pulse.
        Vibration,  ///< Vibrate during the pulse.
        Resistance, ///< Keep a steady wall.
        Off         ///< Disable effects on the fire control.
    };

    /// Per-game-item response curves for the two controller triggers.
    struct TriggerProfile
    {
        /// Aim resistance strength in percent.
        std::int32_t Aim = 0;
        std::int32_t Fire = 0;     ///< Resting resistance of the fire control in percent.
        std::int32_t Recoil = 0;   ///< Strength of a feedback pulse in percent.
        std::int32_t Duration = 0; ///< Pulse length as a percentage of the simulated repeat interval.
        /// Aim threshold as a percentage of travel.
        std::int32_t AimPoint = 0;
        std::int32_t FirePoint = 0;          ///< Fire threshold as a percentage of travel.
        AimMode AimShape = AimMode::Linear;  ///< Resistance curve along the aim control.
        FireMode FireShape = FireMode::Kick; ///< Controller effect during the simulated action.
        /// A pull counts only once the trigger reaches its resistance.
        bool FollowResistance = true;
        /// A kick reaches past the fire point.
        bool CrossBreak = true;
    };

    /// Settings and menu identity for one game profile.
    struct Weapon
    {
        std::string_view Key;    ///< Stable suffix of the profile's settings section.
        std::string_view Label;  ///< Display name for the profile selector.
        TriggerProfile Defaults; ///< Initial controller behavior before user adjustments.
    };

    /// Profile with two zoom stages.
    ///
    /// @note BLACK's scoped view for this ID uses stages one and two.
    constexpr std::int32_t WA2000 = 2;

    /// Built-in trigger profiles indexed by game ID.
    ///
    /// @note The ordering follows BLACK's constructor at 0x1C9FAF.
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
    constexpr std::size_t WeaponCount = std::size(Weapons); ///< Number of game IDs with controller profiles.

    /// The aim trigger's pull, from 0 to 1, or -1 where no trigger aims; and whether it aims.
    struct AimPressure
    {
        float Zoom = -1.f;    ///< Normalized pressure after actuation or -1 without a trigger binding.
        bool Pressed = false; ///< Whether the aim control has crossed its threshold.
    };

    /// A trigger as the HUD shows it: how far it is pulled, where it acts, whether it is pressed or kicks, and
    /// its resistance over its ten zones of travel.
    struct TriggerGauge
    {
        float Travel = 0.f;                    ///< Raw pull normalized from rest to full travel.
        float Actuation = -1.f;                ///< Normalized press point, negative when ungated.
        bool Pressed = false;                  ///< Whether the mapped action is currently down.
        bool Kickback = false;                 ///< Whether the last delivered report requests a pulse.
        std::array<float, 10> Resistance = {}; ///< Normalized force across ten travel zones.
    };

    /// HUD feedback for left and right triggers in physical order.
    using TriggerGauges = std::array<TriggerGauge, 2>;

    /// A controller's report as the triggers see it.
    struct GamepadSample
    {
        std::uint32_t Port = 0;               ///< Zero-based console port.
        foundry::host::ControllerInfo Device; ///< Host connection receiving controller effects.
        bool Connected = false;               ///< Whether the report came from an attached controller.
        /// A button or trigger is held.
        bool Active = false;
        /// The game is in play, rather than in a menu.
        bool Gameplay = false;
        /// Which button each of the game's actions reads.
        std::string_view Bindings;
    };
}
