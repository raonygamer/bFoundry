#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/dualsense/TriggerProfile.hpp>

#include <mutex>
#include <string>

namespace foundry
{
    class Settings;
}

namespace foundry::input
{
    /// Stores global preferences in the adaptive_triggers section and one profile per game item in sections named
    /// weapon_triggers followed by a dot and the item key.
    ///
    /// @note Readable from any thread. The options menu edits one selected profile at a time.
    class FOUNDRY_API TriggerSettings
    {
    public:
        /// Global switch or profile field exposed in the trigger menu.
        enum class Control
        {
            Enabled,          ///< Allow adaptive controller effects.
            Weapon,           ///< Choose the profile being edited.
            AimMode,          ///< Select the resistance curve.
            FireMode,         ///< Select the feedback effect.
            AimPoint,         ///< Travel required to engage aim.
            FirePoint,        ///< Travel required to engage fire.
            FollowResistance, ///< Require reported wall contact when available.
            Aim,              ///< Strength of the aim wall.
            Fire,             ///< Strength of the fire wall.
            Recoil,           ///< Strength of the feedback pulse.
            Duration,         ///< Length of the pulse relative to the action interval.
            CrossBreak        ///< Allow the controller pulse to cross the press threshold.
        };

        /// Snapshot combining the current global preferences with a profile.
        struct Selection
        {
            TriggerProfile Profile; ///< Response settings including the shared kick option.
            bool Effects = false;   ///< Whether controller motor effects are enabled.
        };

        /// Loads the global switches and each profile from settings.
        ///
        /// @param store Runtime settings document retained for updates.
        explicit TriggerSettings(Settings& store);

        /// Reads a profile independently of the menu selection.
        ///
        /// @param weapon Game profile index.
        /// @return Profile and enablement, using zero strengths for an unknown ID.
        Selection GetSelection(std::int32_t weapon) const;

        /// Adjusts the selected field and records changes.
        ///
        /// @param control Setting to display or change.
        /// @param step Signed number of positions to move, zero to read without stepping.
        /// @return Menu text for the resulting selection.
        std::string Value(Control control, std::int32_t step);
        /// Restores global switches and all built-in profiles.
        void Reset();

    private:
        /// Copies a profile into the settings document while holding the lock.
        ///
        /// @param weapon Valid profile index.
        void Save(std::size_t weapon);

        Settings& settings;                                    ///< Borrowed document receiving menu changes.
        mutable std::mutex mutex;                              ///< Guards selection, switches and profile snapshots.
        std::array<TriggerProfile, WeaponCount> profiles = {}; ///< User settings in game ID order.
        std::size_t selected = 0;                              ///< Index being edited in the menu.
        bool enabled = true;                                   ///< Global permission to send effects.
        bool crossBreak = true;                                ///< Whether kick feedback crosses the configured actuation point.
    };
}
