#pragma once

#include <foundry/Export.hpp>

#include <foundry/black/Black.hpp>

#include <foundry/GFunction.hpp>
#include <foundry/GPointer.hpp>
#include <foundry/Padding.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

/// @file
/// EA's Apt, the Flash player BLACK's front end draws its menus with: the values its ActionScript works on (USA
/// default.xbe). The names are Apt's own, as the DWARF of another game built on Apt gives them (The Sims 2:
/// Castaway for the Wii, in HaydnTrigg/Castaway); BLACK's Apt is an older one, so the layouts hold only what
/// BLACK's code shows.

namespace foundry::apt
{
    /// EAStringC's shared buffer: counted, and copied on write. Freed by Apt, to its own heap, once References
    /// drops to zero.
    struct StringData
    {
        std::uint16_t References; ///< Outstanding references to this buffer.
        std::uint16_t Length;     ///< Text bytes excluding the terminating zero.
        std::uint16_t Capacity;   ///< Maximum text length the buffer can hold.
        /// Cached hash of the string.
        ///
        /// @note Zero until Apt hashes the text: Apt makes new strings with zero here (0x0F566A).
        std::uint16_t Hash;
        char Text[1]; ///< Start of the inline character data.
    };

    static_assert(offsetof(StringData, Length) == 2 && offsetof(StringData, Capacity) == 4 && offsetof(StringData, Text) == 8);

    /// EAStringC: a string, as one pointer to its buffer.
    struct EAString
    {
        GPointer<StringData> Data; ///< Shared copy-on-write storage owned by Apt.

        /// The buffer of every empty string, which also marks a free item in a NativeHash.
        FOUNDRY_API static GPointer<StringData>::Resolved s_EmptyInternalData;

        /// Checks the empty-string representations used by Apt.
        ///
        /// @return True for missing storage, the shared empty sentinel or zero length.
        bool IsEmpty() const noexcept
        {
            return !Data || Data.GetAddress() == s_EmptyInternalData.GetAddress() || Data->Length == 0;
        }

        /// Borrows the contents without changing the reference count.
        ///
        /// @return A view valid until Apt changes or releases the buffer, empty for absent storage or length
        ///         beyond capacity.
        std::string_view GetView() const noexcept
        {
            if (!Data || Data->Length > Data->Capacity)
            {
                return {};
            }
            return std::string_view(Data->Text, Data->Length);
        }
    };

    static_assert(sizeof(EAString) == 4);

    /// Discriminators from AptVirtualFunctionTable_Indices.
    ///
    /// @note AptVirtualFunctionTable_Indices: what a value is. BLACK's code checks String, Float, Integer and the
    ///       character instances, CharacterShapeInst to CharacterLevelInst.
    enum class ValueType : std::uint32_t
    {
        Undefined = 0,                ///< No defined value.
        String = 1,                   ///< Reference to an AptString.
        Property = 2,                 ///< Script property descriptor.
        None = 3,                     ///< Apt's no-value marker.
        Register = 4,                 ///< Interpreter register reference.
        Boolean = 5,                  ///< Script truth value.
        Float = 6,                    ///< Single-precision numeric value.
        Integer = 7,                  ///< Signed whole number.
        Lookup = 8,                   ///< Name awaiting resolution.
        NativeFunction = 9,           ///< Callable backed by native code.
        Extern = 11,                  ///< External object linked to game variables.
        CharacterShapeInst = 12,      ///< Placed vector shape.
        CharacterSpriteInst = 13,     ///< Nested timeline clip.
        CharacterButtonInst = 14,     ///< Interactive button.
        CharacterTextInst = 15,       ///< Editable text field.
        CharacterStaticTextInst = 16, ///< Fixed text artwork.
        CharacterMorphInst = 17,      ///< Shape with an interpolation ratio.
        CharacterAnimationInst = 18,  ///< Loaded movie timeline.
        CharacterLevelInst = 19,      ///< Display level containing a movie.
    };

    struct NativeHash;

    /// The first of AptValue's virtual methods, all thiscall.
    struct ValueMethods
    {
        GFunction<void()> AddRef;  ///< Acquires another reference to this value.
        GFunction<void()> Release; ///< Drops one reference, potentially releasing the value.
        Padding<4> Unknown8;       ///< Unmapped bytes before GetNativeHash.
        /// GetNativeHashVirtual: the value's members, or null where it has none.
        ///
        /// @note Apt calls it at 0x100ED1.
        GFunction<GPointer<NativeHash>(InRegister<bjit::guest::Register::ECX, GPointer<Value>>)> GetNativeHash;
    };

    static_assert(offsetof(ValueMethods, GetNativeHash) == 0x0C);

    /// Common AptValue header of ActionScript objects.
    ///
    /// @note AptValue: anything ActionScript works on. BLACK's is two words, where Castaway's is three.
    struct Value
    {
        /// In Bits: mbIsDefined, and meValueType, the top 7 bits.
        static constexpr std::uint32_t DefinedFlag = 0x10;
        static constexpr std::uint32_t TypeShift = 25; ///< Position of the seven-bit value type within Bits.

        GPointer<const ValueMethods> Methods; ///< Virtual dispatch table for this instance.
        std::uint32_t Bits;                   ///< Packed type and lifecycle flags.

        /// Decodes the type only for a defined value.
        ///
        /// @return The encoded discriminator, or Undefined if DefinedFlag is clear.
        ValueType GetType() const noexcept
        {
            return Bits & DefinedFlag ? static_cast<ValueType>(Bits >> TypeShift) : ValueType::Undefined;
        }

        /// Checks for an instance in the display list type range.
        ///
        /// @return True for values from CharacterShapeInst through CharacterLevelInst.
        bool IsCharacter() const noexcept
        {
            const ValueType kind = GetType();
            return kind >= ValueType::CharacterShapeInst && kind <= ValueType::CharacterLevelInst;
        }
    };

    static_assert(sizeof(Value) == 8);

    /// AptString wrapping an ActionScript string.
    ///
    /// @note AptString, an ActionScript string. Apt keeps the free ones in a list through NextFree, at 0x2F4310
    ///       (0x0F5607).
    struct String
    {
        apt::Value Value;          ///< Header carrying the type and dispatch table.
        EAString Text;             ///< Shared buffer holding the string contents.
        GPointer<String> NextFree; ///< Link used only while this object is free.

        /// Makes an Apt string from a terminated guest string.
        ///
        /// @note The routine at 0x0F5600 reuses a free entry or allocates 0x10 bytes.
        FOUNDRY_API static GFunction<GPointer<String>(GPointer<const char>)>::Resolved Create;
    };

    static_assert(offsetof(String, Text) == 0x08 && sizeof(String) == 0x10);

    /// ActionScript number stored in single precision.
    struct Float
    {
        apt::Value Value; ///< Header carrying the type and dispatch table.
        float Number;     ///< Floating-point payload of the value.
    };

    /// ActionScript number stored as a signed integer.
    struct Integer
    {
        apt::Value Value;    ///< Header carrying the type and dispatch table.
        std::int32_t Number; ///< Integral payload of the value.
    };

    static_assert(offsetof(Float, Number) == 0x08 && offsetof(Integer, Number) == 0x08);

    /// AptHashItem: one member. Key is EAString::s_EmptyInternalData, or null, where the item is free.
    struct HashItem
    {
        EAString Key;               ///< Property name or the empty marker for a free slot.
        GPointer<apt::Value> Value; ///< Property contents borrowed from Apt.
    };

    static_assert(sizeof(HashItem) == 8);

    /// AptNativeHash: an object's members, open-addressed, and its prototype.
    struct FOUNDRY_API NativeHash
    {
        std::uint32_t TotalSize;  ///< Number of slots including unoccupied ones.
        GPointer<HashItem> Items; ///< Open-addressed array owned by the guest object.
        /// Mp__proto__: the object whose members this object inherits.
        GPointer<apt::Value> Proto;

        /// Searches this object's own members ignoring case.
        ///
        /// @param name Member name to match.
        /// @return The borrowed value, or null if absent, storage is missing or the table exceeds 65536 slots.
        GPointer<apt::Value> Find(std::string_view name) const noexcept;
    };

    static_assert(offsetof(NativeHash, Proto) == 0x08);

    /// AptBasePtrStack: the values ActionScript works on.
    struct ValueStack
    {
        std::int32_t Count;                      ///< Number of live stack entries.
        std::int32_t Capacity;                   ///< Number of available slots.
        GPointer<GPointer<apt::Value>> Elements; ///< Guest array of value references.
    };

    /// AptActionInterpreter: Apt's ActionScript machine.
    struct ActionInterpreter
    {
        ValueStack Stack;              ///< Operand stack used by running scripts.
        Padding<0x30 - 0x0C> UnknownC; ///< Unmapped bytes before CurrentFunction.
        /// Address of the active script function.
        ///
        /// @note mpCurrentFunction: the script function running, which SetVariable reads at 0x100EA3.
        bjit::guest::Address CurrentFunction;

        /// Assigns an interpreter variable or member.
        ///
        /// @note (this, context, global, lookInFunctionScope, member), the value in EAX and the EAStringC name in
        ///       EDX.
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::EAX, GPointer<Value>>, InRegister<bjit::guest::Register::EDX, GPointer<const EAString>>, GPointer<ActionInterpreter>, GPointer<Value>, std::int32_t, std::int32_t, std::int32_t)>::Resolved SetVariable;
        /// Looks up a variable using the supplied scope flags.
        ///
        /// @note (context, with, name, global, lookInFunctionScope, member), the interpreter in ECX.
        FOUNDRY_API static GFunction<GPointer<Value>(InRegister<bjit::guest::Register::ECX, GPointer<ActionInterpreter>>, GPointer<Value>, GPointer<Value>, GPointer<const EAString>, std::int32_t, std::int32_t, std::int32_t)>::Resolved GetVariable;
    };

    static_assert(offsetof(ActionInterpreter, CurrentFunction) == 0x30);

    /// Compares ActionScript names without regard to letter case.
    ///
    /// @param left First spelling.
    /// @param right Spelling to compare.
    /// @return True when their lengths and case-folded bytes agree.
    FOUNDRY_API bool SameName(std::string_view left, std::string_view right) noexcept;

    /// Borrows the contents of an ActionScript string.
    ///
    /// @param value Value to inspect, possibly null.
    /// @return A view valid until Apt changes or releases the string, empty for null, invalid or non-string
    ///         values.
    FOUNDRY_API std::string_view Text(GPointer<const Value> value) noexcept;

    /// Reads numeric values and complete decimal integer strings.
    ///
    /// @param value Value to inspect, possibly null.
    /// @return The number as a double, or no value for null, unsupported types, trailing characters or a string
    ///         outside the signed 64-bit range.
    FOUNDRY_API std::optional<double> Number(GPointer<const Value> value) noexcept;
}
