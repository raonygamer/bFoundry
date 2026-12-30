#pragma once

#include <foundry/black/ScriptObject.hpp>

/// @file
/// Prop commands in BLACK's level scripts (USA default.xbe).

namespace black
{
    struct UnitProp;

    /// The authored portion of a command shared by all its targets.
    ///
    /// @note 0x1B4CC7 reads the target count and 0x1B4CD3 sign-extends the
    /// command before invoking the prop method at virtual offset 0x5C.
    struct PropCommand
    {
        /// The cases used for barriers and moving doors.
        enum class Action : std::int8_t
        {
            Attach = 2,  ///< 0x1E3D52 inserts the object into the active world.
            Animate = 3, ///< 0x1E3D81 starts its scripted movement.
        };

        Padding<4> Unknown0; ///< Script header.
        std::uint8_t Count;  ///< Number of resolved target slots.
        Padding<3> Unknown5; ///< Other command fields.
        Action Operation;    ///< Other values control damage and physics.
    };

    /// Script output that sends a single authored command to a list of props.
    ///
    /// @note 0x1D81F7 installs the methods. The initializer at 0x1C2250
    /// allocates the pointer array. Trigger at 0x1B4CC0 walks these targets.
    struct PropAction
    {
        ScriptObject Object;                  ///< Action identity and script links.
        Padding<8> Unknown18;                 ///< Local script state.
        GPointer<const PropCommand> Command;  ///< Authored command.
        GPointer<GPointer<UnitProp>> Targets; ///< Resolved in the current resident unit.

        FOUNDRY_API static GPointer<ScriptObjectMethods>::Resolved Methods; ///< Distinguishes prop commands from other outputs.

        /// Dispatches the command to its resolved targets.
        ///
        /// @note USA 0x1B4CC0, virtual +8 on Methods. The action is in ECX and ret 4 removes the instigator.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<ScriptObject>>, GPointer<void>)>::Resolved Trigger;
    };

    static_assert(offsetof(PropCommand, Count) == 4 && offsetof(PropCommand, Operation) == 8);
    static_assert(offsetof(PropAction, Command) == 0x20 && offsetof(PropAction, Targets) == 0x24 && sizeof(PropAction) == 0x28);
}
