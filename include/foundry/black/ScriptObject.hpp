#pragma once

#include <foundry/Padding.hpp>
#include <foundry/black/Black.hpp>

/// @file
/// What every object a level's script makes has in common (USA default.xbe).

namespace black
{
    using foundry::Padding;

    struct ScriptObject;

    /// The first methods of a script object's virtual table.
    struct ScriptObjectMethods
    {
        /// Advances the object by seconds.
        GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<ScriptObject>>, float)> Update;
        /// Triggers the objects it links to, ScriptObject::FireLinks for all but the areas.
        GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<ScriptObject>>, GPointer<void>)> FireLinks;
        /// Does what the object is for, as a spawn's starts or stops it.
        GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<ScriptObject>>, GPointer<void>)> Trigger;
        /// Returns the object to how the level starts it.
        GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<ScriptObject>>)> Reset;
    };

    static_assert(offsetof(ScriptObjectMethods, FireLinks) == 0x4 && offsetof(ScriptObjectMethods, Trigger) == 0x8 && sizeof(ScriptObjectMethods) == 0x10);

    /// The start of every object of a level's script: a spawn, an area, a counter, a relay, an order, and each
    /// character too.
    ///
    /// BLACK scripts a level by links. An object that has done its part, as an area the player enters or a character
    /// that dies, fires: it triggers every object it links to.
    ///
    /// @note The constructors clear Key, Links and LinkCount (0x197300) and the second pass fills them. A character
    ///       takes its spawn's key and links (0x1AF8D4, 0x1AF97F).
    struct ScriptObject
    {
        GPointer<ScriptObjectMethods> Methods;  ///< Its virtual table.
        Padding<0x8 - 0x4> Unknown4;            ///< Unmapped bytes before Key.
        std::array<std::uint32_t, 2> Key;       ///< Low and high halves of its key; a dead character's is cleared.
        GPointer<GPointer<ScriptObject>> Links; ///< The objects it triggers, null for those not found.
        std::uint8_t LinkCount;                 ///< How many Links has.
        Padding<0x18 - 0x15> Unknown15;         ///< Unmapped bytes to the end of ScriptObject.

        /// @return Both halves of its key.
        std::uint64_t ID() const noexcept
        {
            return (static_cast<std::uint64_t>(Key[1]) << 32) | Key[0];
        }

        /// Triggers the objects this one links to.
        ///
        /// @note (object in ECX, instigator): ret 4. Virtual at +4 for every class but the areas' (0x1BF670, which
        ///       goes on here) and one at 0x1C1540. A dying character is its own instigator (SetLifeState, 0x1D2D90,
        ///       and its copies at 0x1D5521 and 0x1DA2A0), and nothing else is: the others pass on who set them off.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<ScriptObject>>, GPointer<void>)>::Resolved FireLinks;
    };

    static_assert(offsetof(ScriptObject, Key) == 0x8 && offsetof(ScriptObject, Links) == 0x10 && offsetof(ScriptObject, LinkCount) == 0x14 && sizeof(ScriptObject) == 0x18);
}
