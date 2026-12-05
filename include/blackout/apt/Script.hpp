#pragma once

#include <blackout/Export.hpp>

#include <blackout/apt/AptCharacter.hpp>
#include <blackout/apt/AptValue.hpp>
#include <blackout/apt/NameTable.hpp>

#include <blackout/GFunction.hpp>
#include <blackout/GPointer.hpp>
#include <blackout/GSymbol.hpp>

#include <array>
#include <concepts>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

namespace blackout::apt
{
    // ActionScript, through Apt's own functions: sets and reads variables and members, makes
    // strings, and calls methods, as the game's code does. Each call runs the game's
    // function on the calling thread, which must be the one that runs Apt, the title's main
    // thread, from a hook; Apt is not thread-safe. Each fails where the runtime has not named
    // the functions it needs, and throws TitleCallEnded where the game's does not return,
    // for the hook to end on.
    class BLACKOUT_API Script
    {
    public:
        explicit Script(const GSymbolTable& symbols);
        Script(const Script&) = delete;
        Script& operator=(const Script&) = delete;
        ~Script();

        // ActionScript's `path = text`, from level 0, as AptSetVariable does it.
        bool setVariable(std::string_view path, std::string_view text);

        // The value at path, from level 0, or null. Apt holds no reference to it for the
        // caller: valid until Apt next collects its garbage, in its next update.
        GPointer<Value> variable(std::string_view path);

        // object.name = value.
        bool setMember(GPointer<Value> object, std::string_view name, GPointer<Value> value);
        // object.name = null, which setVariable stores as undefined (it tests the value
        // for null at 0x100EE9). Not for _global, whose path reads the value unchecked.
        bool clearMember(GPointer<Value> object, std::string_view name);
        // object.name = text, as a new string.
        bool setMember(GPointer<Value> object, std::string_view name, std::string_view text);

        // A new string holding text, which Apt frees once nothing refers to it, or null.
        GPointer<String> newString(std::string_view text);

        // target.method(arguments...), the arguments strings, as AptCallFunction does it;
        // target is a path from level 0. Its result is dropped.
        template <std::convertible_to<std::string_view>... Arguments>
        bool call(std::string_view target, std::string_view method, const Arguments&... arguments)
        {
            const std::array<std::string_view, sizeof...(Arguments) + 2> texts{ target, method, std::string_view(arguments)... };
            std::array<GPointer<const char>, texts.size()> staged = {};
            if (!m_CallFunction || !stage(texts, staged))
            {
                return false;
            }
            return callFunction(staged, std::make_index_sequence<sizeof...(Arguments)>());
        }

        // Duplicates the clip at target, a path from level 0, as name at depth in its parent,
        // which is parent; the copy, or null. depth is ActionScript's, which Flash keeps
        // 16384 higher: the copy's own depth() is depth + 16384.
        GPointer<CIH> duplicateClip(GPointer<CIH> parent, std::string_view target, std::string_view name, std::int32_t depth);

        // The member named name of object, its own or inherited, or null.
        static GPointer<Value> member(GPointer<Value> object, std::string_view name);

        // object's members, or null.
        static GPointer<NativeHash> members(GPointer<Value> object);

    private:
        using Text = GPointer<const char>;
        template <std::size_t>
        using TextAt = Text;

        // Copies texts into title memory, each a C string, for staged to point at: valid
        // until the next call stages others.
        bool stage(std::span<const std::string_view> texts, std::span<Text> staged);

        template <std::size_t... Indices>
        bool callFunction(std::span<const Text> staged, std::index_sequence<Indices...>)
        {
            // void AptCallFunction(const char* method, char* result, int count, ...), cdecl,
            // with the target in EAX. It copies the result into result unbounded, so none
            // is asked for.
            const GFunction<void(Text, GPointer<char>, std::int32_t, TextAt<Indices>...)> function(m_CallFunction->address());
            function.withRegisters({ { bjit::Register::EAX, staged[0].address() } }, staged[1], nullptr, static_cast<std::int32_t>(sizeof...(Indices)), staged[Indices + 2]...);
            return true;
        }

        // AptActionInterpreter::setVariable(this, context, global, lookInFunctionScope,
        // member), stdcall, with the value in EAX and the name in EDX.
        using SetVariable = bool(GPointer<ActionInterpreter>, GPointer<Value>, std::int32_t, std::int32_t, std::int32_t);
        // AptActionInterpreter::getVariable(context, with, name, global,
        // lookInFunctionScope, member), thiscall.
        using GetVariable = GPointer<Value>(GPointer<Value>, GPointer<Value>, GPointer<const EAString>, std::int32_t, std::int32_t, std::int32_t);
        // AptString::Create(text), cdecl.
        using CreateString = GPointer<String>(Text);
        // AptSetVariable(path, text), cdecl.
        using SetVariableText = void(Text, Text);
        // _AptGetAnimationAtLevel(), the level in EAX.
        using AnimationAtLevel = GPointer<CIH>();

        NameTable m_Names;
        GPointer<char> m_Stage;
        std::uint32_t m_StageCapacity = 0;
        GFunction<SetVariable> m_SetVariable;
        GFunction<GetVariable> m_GetVariable;
        // AptCallFunction, variadic: called by the arguments it is given.
        const GSymbol* m_CallFunction = nullptr;
        GFunction<CreateString> m_CreateString;
        GFunction<SetVariableText> m_SetVariableText;
        GFunction<AnimationAtLevel> m_AnimationAtLevel;
    };
}
