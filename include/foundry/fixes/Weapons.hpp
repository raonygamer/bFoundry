#pragma once

#include <foundry/Export.hpp>

namespace foundry
{
    class HookGroup;
}

namespace black
{
    struct WeaponInstance;
}

namespace foundry::fixes
{
    /// Observes the local player's current item during the game's timing updates.
    ///
    /// @note Called on the title thread under the listener lock. Borrowed references expire on return. Do not
    ///       replace the listener from a callback.
    class WeaponEvents
    {
    public:
        /// Allows the listener to adjust the magnification for this step.
        ///
        /// @param weapon Current instance in the player's hands.
        /// @param previous Magnification before the step.
        /// @param next Proposed magnification, writable during this call.
        /// @param frameShare Fraction of a console step represented by the current update.
        virtual void Zoom(black::WeaponInstance& weapon, float previous, float& next, float frameShare) = 0;

        /// Reports a discharge detected in the completed update.
        ///
        /// @param weapon Current instance in the player's hands.
        /// @param interval Game's interval in seconds before the next shot.
        virtual void Shot(const black::WeaponInstance& weapon, float interval) = 0;

    protected:
        /// Leaves destruction to the concrete listener's owner.
        ~WeaponEvents() = default;
    };

    /// Replaces the listener under the dispatch lock and waits for any active callback to finish.
    ///
    /// @param events Listener to borrow until replaced, or null to stop receiving events.
    /// @note Sets the listener to the weapon in hand, or none. Once it returns, the one it replaced is no longer
    ///       called.
    FOUNDRY_API void SetWeaponEvents(WeaponEvents* events);

    /// Use the suppressor of the weapon that owns a positional sound channel.
    ///
    /// @param hooks Holds the selection hook for the lifetime of the runtime.
    FOUNDRY_API void RouteWeaponSounds(HookGroup& hooks);

    /// Installs frame timing for the game's first-person animations and effects when both routines and the
    /// required code sites match.
    ///
    /// @param hooks Group retaining the installed hooks until teardown.
    /// @note BLACK's weapons recoil, sway and zoom by a share of the way each step, and wait between shots in
    ///       whole steps of a thirtieth: above the console's frame rate they settled faster and fired early.
    ///       Their easing now follows the frame clock, and their waits keep the console's cadence, as does a
    ///       reload's blur. Needs the frame clock.
    FOUNDRY_API void TimeWeaponsInFrameTime(HookGroup& hooks);

    /// Scales player movement to the measured time when the instruction site matches.
    ///
    /// @param hooks Group retaining the installed hooks until teardown.
    /// @note The player's running speed per step, likewise. Needs the frame clock.
    FOUNDRY_API void MovePlayerInFrameTime(HookGroup& hooks);
}
