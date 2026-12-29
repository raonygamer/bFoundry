#pragma once

#include <foundry/black/ScriptObject.hpp>

/// @file
/// Type 11 in the level's script and its position tests (USA default.xbe).

namespace black
{
    struct Character;

    /// A volume tested by the mission object's dispatcher at 0x1E7FF0.
    ///
    /// @note The constructor at 0x1D7B3E installs Methods. Type 12 shares the dispatcher's lists but
    ///       has a different layout. The test at +0x48 on Methods operates on a 16-byte aligned position.
    struct AreaTrigger
    {
        /// Actions selected at 0x1C9457 after a successful test.
        enum class Action : std::uint32_t
        {
            Fire,     ///< Trigger the script's links.
            Activate, ///< Activate the unit following the one named by this volume.
            Advance   ///< Advance to the unit named by this volume.
        };

        ScriptObject Object;                         ///< Script identity, methods and outputs.
        foundry::Padding<0x70 - 0x18> Unknown18;     ///< Unmapped bytes before the inverse transform.
        std::array<std::array<float, 4>, 4> Inverse; ///< World to box, translation in the last row.
        foundry::Padding<0x11C - 0xB0> UnknownB0;    ///< Unmapped bytes before Armed.
        std::uint8_t Armed;                          ///< Cleared by the dispatcher at 0x1E8055 when Test returns true.
        std::uint8_t Inside;                         ///< Remembered side for enter and exit modes at 0x1C9397.
        foundry::Padding<2> Unknown11E;              ///< Unmapped bytes before Mode.
        std::uint32_t Mode;                          ///< Zero for one shot, one and two for crossings, three for continuous, four for visibility.
        Action Operation;                            ///< What an entry does.
        foundry::Padding<8> Unknown128;              ///< Unmapped bytes before Half.
        std::array<float, 3> Half;                   ///< Upper extents in local space at 0x1BF560.
        foundry::Padding<4> Unknown13C;              ///< Fourth lane of the upper bound.
        std::array<float, 3> Minimum;                ///< Lower extents at 0x1BF517, 0x1BF540 and 0x1BF54D.
        foundry::Padding<4> Unknown14C;              ///< Fourth lane of the lower bound.
        std::uint8_t PointOnly;                      ///< Test the end alone instead of sweeping both positions at 0x1C92DC.

        FOUNDRY_API static GPointer<ScriptObjectMethods>::Resolved Methods; ///< Type 11 dispatch table.

        /// Reads the unit number encoded by the script key.
        ///
        /// @note (area in EAX) called at 0x1C946A and 0x1C9484 before the two streaming requests.
        FOUNDRY_API static GFunction<int(InRegister<bjit::guest::Register::EAX, GPointer<AreaTrigger>>)>::Resolved Unit;

        /// Tests movement from World::Local.PreviousPosition to the supplied feet.
        ///
        /// @note (area in EAX, position in EBX): movaps at 0x1C927F, AL reports intersection.
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::EAX, GPointer<AreaTrigger>>, InRegister<bjit::guest::Register::EBX, GPointer<std::array<float, 4>>>)>::Resolved Crosses;

        /// Dispatches the area's action and reports whether to disarm it.
        ///
        /// @note (area in ECX, position, instigator): ret 8. Tests the swept volume at 0x1C937A.
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::ECX, GPointer<AreaTrigger>>, GPointer<std::array<float, 4>>, GPointer<Character>)>::Resolved Test;
    };

    static_assert(offsetof(AreaTrigger, Inverse) == 0x70 && offsetof(AreaTrigger, Armed) == 0x11C && offsetof(AreaTrigger, Inside) == 0x11D);
    static_assert(offsetof(AreaTrigger, Mode) == 0x120 && offsetof(AreaTrigger, Operation) == 0x124 && offsetof(AreaTrigger, Half) == 0x130);

    static_assert(offsetof(AreaTrigger, Minimum) == 0x140 && offsetof(AreaTrigger, PointOnly) == 0x150);

    /// Area outputs selecting the scene for the local viewpoint.
    ///
    /// @note The Trigger methods at 0x1C2370 and 0x1C22E0 write the keys at World + 0x5C90 and +0x5C98.
    struct SceneAction
    {
        FOUNDRY_API static GPointer<ScriptObjectMethods>::Resolved Type31; ///< Table set at 0x1D8143.
        FOUNDRY_API static GPointer<ScriptObjectMethods>::Resolved Type32; ///< Table set at 0x1D8171.
    };
}
