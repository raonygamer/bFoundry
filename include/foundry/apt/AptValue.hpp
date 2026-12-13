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

// EA's Apt, the Flash player BLACK's front end draws its menus with: the values its
// ActionScript works on (USA default.xbe). The names are Apt's own, as the DWARF of another
// game built on Apt gives them (The Sims 2: Castaway for the Wii, in HaydnTrigg/Castaway);
// BLACK's Apt is an older one, so the layouts hold only what BLACK's code shows.
namespace foundry::apt
{
    // EAStringC's shared buffer: counted, and copied on write. Freed by Apt, to its own heap,
    // once References drops to zero.
    struct StringData
    {
        std::uint16_t References;
        std::uint16_t Length;
        std::uint16_t Capacity;
        // Zero until Apt hashes the text: Apt makes new strings with zero here (0x0F566A).
        std::uint16_t Hash;
        char Text[1];
    };

    static_assert(offsetof(StringData, Length) == 2 && offsetof(StringData, Capacity) == 4 && offsetof(StringData, Text) == 8);

    // EAStringC: a string, as one pointer to its buffer.
    struct EAString
    {
        GPointer<StringData> Data;

        // The buffer of every empty string, which also marks a free item in a NativeHash.
        FOUNDRY_API static GPointer<StringData>::Resolved s_EmptyInternalData;

        bool IsEmpty() const noexcept
        {
            return !Data || Data.GetAddress() == s_EmptyInternalData.GetAddress() || Data->Length == 0;
        }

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

    // AptVirtualFunctionTable_Indices: what a value is. BLACK's code checks String, Float,
    // Integer and the character instances, CharacterShapeInst to CharacterLevelInst.
    enum class ValueType : std::uint32_t
    {
        Undefined = 0,
        String = 1,
        Property = 2,
        None = 3,
        Register = 4,
        Boolean = 5,
        Float = 6,
        Integer = 7,
        Lookup = 8,
        NativeFunction = 9,
        Extern = 11,
        CharacterShapeInst = 12,
        CharacterSpriteInst = 13,
        CharacterButtonInst = 14,
        CharacterTextInst = 15,
        CharacterStaticTextInst = 16,
        CharacterMorphInst = 17,
        CharacterAnimationInst = 18,
        CharacterLevelInst = 19,
    };

    struct NativeHash;

    // The first of AptValue's virtual methods, all thiscall.
    struct ValueMethods
    {
        GFunction<void()> AddRef;
        GFunction<void()> Release;
        Padding<4> Unknown8;
        // GetNativeHashVirtual: the value's members, or null where it has none. Apt calls
        // it at 0x100ED1.
        GFunction<GPointer<NativeHash>(InRegister<bjit::guest::Register::ECX, GPointer<Value>>)> GetNativeHash;
    };

    static_assert(offsetof(ValueMethods, GetNativeHash) == 0x0C);

    // AptValue: anything ActionScript works on. BLACK's is two words, where Castaway's is
    // three.
    struct Value
    {
        // In Bits: mbIsDefined, and meValueType, the top 7 bits.
        static constexpr std::uint32_t DefinedFlag = 0x10;
        static constexpr std::uint32_t TypeShift = 25;

        GPointer<const ValueMethods> Methods;
        std::uint32_t Bits;

        ValueType GetType() const noexcept
        {
            return Bits & DefinedFlag ? static_cast<ValueType>(Bits >> TypeShift) : ValueType::Undefined;
        }

        bool IsCharacter() const noexcept
        {
            const ValueType kind = GetType();
            return kind >= ValueType::CharacterShapeInst && kind <= ValueType::CharacterLevelInst;
        }
    };

    static_assert(sizeof(Value) == 8);

    // AptString, an ActionScript string. Apt keeps the free ones in a list through
    // NextFree, at 0x2F4310 (0x0F5607).
    struct String
    {
        apt::Value Value;
        EAString Text;
        GPointer<String> NextFree;

        FOUNDRY_API static GFunction<GPointer<String>(GPointer<const char>)>::Resolved Create;
    };

    static_assert(offsetof(String, Text) == 0x08 && sizeof(String) == 0x10);

    struct Float
    {
        apt::Value Value;
        float Number;
    };

    struct Integer
    {
        apt::Value Value;
        std::int32_t Number;
    };

    static_assert(offsetof(Float, Number) == 0x08 && offsetof(Integer, Number) == 0x08);

    // AptHashItem: one member. Key is EAString::s_EmptyInternalData, or null, where the item is free.
    struct HashItem
    {
        EAString Key;
        GPointer<apt::Value> Value;
    };

    static_assert(sizeof(HashItem) == 8);

    // AptNativeHash: an object's members, open-addressed, and its prototype.
    struct FOUNDRY_API NativeHash
    {
        std::uint32_t TotalSize;
        GPointer<HashItem> Items;
        // mp__proto__: the object whose members this object inherits.
        GPointer<apt::Value> Proto;

        // The member named name, case ignored as ActionScript does, or null.
        GPointer<apt::Value> Find(std::string_view name) const noexcept;
    };

    static_assert(offsetof(NativeHash, Proto) == 0x08);

    // AptBasePtrStack: the values ActionScript works on.
    struct ValueStack
    {
        std::int32_t Count;
        std::int32_t Capacity;
        GPointer<GPointer<apt::Value>> Elements;
    };

    // AptActionInterpreter: Apt's ActionScript machine.
    struct ActionInterpreter
    {
        ValueStack Stack;
        Padding<0x30 - 0x0C> UnknownC;
        // mpCurrentFunction: the script function running, which SetVariable reads at
        // 0x100EA3.
        bjit::guest::Address CurrentFunction;

        // (this, context, global, lookInFunctionScope, member), the value in EAX and the
        // EAStringC name in EDX.
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::EAX, GPointer<Value>>, InRegister<bjit::guest::Register::EDX, GPointer<const EAString>>, GPointer<ActionInterpreter>, GPointer<Value>, std::int32_t, std::int32_t, std::int32_t)>::Resolved SetVariable;
        // (context, with, name, global, lookInFunctionScope, member), the interpreter in ECX.
        FOUNDRY_API static GFunction<GPointer<Value>(InRegister<bjit::guest::Register::ECX, GPointer<ActionInterpreter>>, GPointer<Value>, GPointer<Value>, GPointer<const EAString>, std::int32_t, std::int32_t, std::int32_t)>::Resolved GetVariable;
    };

    static_assert(offsetof(ActionInterpreter, CurrentFunction) == 0x30);

    // Whether two names are the same, case ignored as ActionScript's names are.
    FOUNDRY_API bool SameName(std::string_view left, std::string_view right) noexcept;

    // The text of a string value; empty for any other.
    FOUNDRY_API std::string_view Text(GPointer<const Value> value) noexcept;

    // The number a value holds: a float, an integer, or a string of a decimal integer.
    FOUNDRY_API std::optional<double> Number(GPointer<const Value> value) noexcept;
}
