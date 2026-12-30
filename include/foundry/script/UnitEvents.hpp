#pragma once

#include <foundry/events/Event.hpp>
#include <foundry/script/UnitScript.hpp>

namespace black
{
    struct UnitSlot;
}

/// Changes to a mission's unit scripts and their lifetime.
namespace foundry::script
{
    /// Identifies a unit independently of which physical slot the game assigned.
    struct Unit
    {
        std::uint8_t Level;  ///< Disc level number.
        std::uint8_t Stage;  ///< Stage of the mission.
        std::int32_t Number; ///< One-based unit number.
        std::uint64_t Load;  ///< Unique relocation within this run, shared across checkpoint retries.
    };

    /// Runs once per relocation before the game sizes the script's lists.
    ///
    /// @note Synchronous on BLACK's loader thread. The script and slot are borrowed until the handler returns.
    ///       Keep a copy of the location or object keys if needed later. Registration order breaks priority ties.
    struct Preparing final : events::EventOf<Preparing>
    {
        static constexpr std::string_view Name = "foundry.unit.preparing"; ///< Event bus key.

        /// @param location Unit being prepared.
        /// @param slot Resources available to this unit.
        /// @param script Editor shared by subscribers in event order.
        Preparing(Unit location, const black::UnitSlot& slot, UnitScript& script) noexcept :
            Location(location),
            Slot(slot),
            Script(script)
        {
        }

        const Unit Location;         ///< Location of the incoming unit.
        const black::UnitSlot& Slot; ///< Relocated scenery and models for this unit.
        UnitScript& Script;          ///< Editable script, including earlier contributions.
    };

    /// Gives script contributors a chance to invalidate cached edits before a retry.
    ///
    /// @note Runs synchronously before BLACK looks up the stage. Compare the rules used for
    ///       this load with the current rules. A changed rule needs a new preparation even
    ///       when the underlying level and difficulty number are identical.
    struct Reusing final : events::EventOf<Reusing>
    {
        static constexpr std::string_view Name = "foundry.unit.reusing"; ///< Event bus key.

        /// @param location Previously prepared script considered for reuse.
        explicit Reusing(Unit location) noexcept :
            Location(location)
        {
        }

        /// Requests a fresh file and a normal Preparing event for every contributor.
        void Reload() noexcept
        {
            reload = true;
        }

        /// @return True once any contributor has requested a fresh script.
        bool NeedsReload() const noexcept
        {
            return reload;
        }

        const Unit Location; ///< Identity of the cached script.

    private:
        bool reload = false; ///< Later subscribers cannot cancel a previous request.
    };

    /// An active script can restart without loading its unit again.
    enum class Phase
    {
        Activated,   ///< BLACK created the script's objects.
        Deactivated, ///< The objects were taken out of the world.
        Released,    ///< The stage left both cache and live simulation and cannot be activated again.
    };

    /// A script lifetime change. No stage pointers escape this event.
    ///
    /// @note Count visits to the same Load to distinguish checkpoint reactivation from a fresh load.
    ///       A retained stage stays active across handovers. Its final Deactivated and Released
    ///       arrive together after world objects have stopped using it.
    struct UnitChanged final : events::EventOf<UnitChanged>
    {
        static constexpr std::string_view Name = "foundry.unit.changed"; ///< Event bus key.

        /// @param location Unit whose state changed.
        /// @param phase Completed transition.
        /// @param visits Activations since the file was loaded.
        UnitChanged(Unit location, Phase phase, std::uint32_t visits) noexcept :
            Location(location),
            State(phase),
            Visits(visits)
        {
        }

        const Unit Location;        ///< Unit the change concerns.
        const Phase State;          ///< What the title just finished.
        const std::uint32_t Visits; ///< Zero until the first activation.
    };
}
