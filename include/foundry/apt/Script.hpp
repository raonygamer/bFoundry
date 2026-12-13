#pragma once

#include <foundry/Export.hpp>

#include <foundry/apt/AptCharacter.hpp>
#include <foundry/apt/AptValue.hpp>
#include <foundry/apt/NameTable.hpp>

#include <foundry/GFunction.hpp>
#include <foundry/GPointer.hpp>
#include <foundry/black/Black.hpp>

#include <array>
#include <concepts>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

namespace foundry::apt
{
    /// Reads and changes ActionScript state through Apt's own functions.
    ///
    /// @note Call from a hook on the title's main thread. Apt runs on the calling thread and is not thread-safe.
    ///       A missing routine fails its operation. If title code does not return, let TitleCallEnded end the
    ///       hook.
    class FOUNDRY_API Script
    {
    public:
        /// Starts with an empty name table and no argument storage.
        Script() = default;
        /// Keeps the guest argument buffer and interned names under one owner.
        Script(const Script&) = delete;
        /// Keeps the guest argument buffer and interned names under one owner.
        Script& operator=(const Script&) = delete;
        /// Releases the argument buffer and interned names after the title stops.
        ~Script();

        /// Assigns text through AptSetVariable from level zero.
        ///
        /// @param path ActionScript path from level zero.
        /// @param text Text copied into guest memory.
        /// @return True if the call ran, false if the function or staging space is unavailable.
        bool SetVariable(std::string_view path, std::string_view text);

        /// Reads a variable in global and function scope from level zero.
        ///
        /// @note As at 0x101740, Apt keeps no reference for the caller. Use the result before the next update can
        ///       collect it.
        /// @param path ActionScript path from level zero.
        /// @return The borrowed value or null if lookup, name allocation or root resolution fails.
        GPointer<Value> Variable(std::string_view path);

        /// Sets a member to an existing Apt value.
        ///
        /// @param object Script object whose properties are accessed.
        /// @param name Member name.
        /// @param value Non-null value assigned to the property.
        /// @return True if the interpreter accepts the assignment, false for missing inputs, unavailable
        ///         functions or key allocation failure.
        bool SetMember(GPointer<Value> object, std::string_view name, GPointer<Value> value);
        /// Sets an object's member to undefined.
        ///
        /// @note SetVariable tests null at 0x100EE9. Never pass _global, whose path reads the value unchecked.
        /// @param object Script object whose properties are accessed.
        /// @param name Member name.
        /// @return True if accepted, false if the object, key or setter is unavailable or the interpreter rejects
        ///         the assignment.
        bool ClearMember(GPointer<Value> object, std::string_view name);
        /// Sets a member to a newly created Apt string.
        ///
        /// @param object Script object whose properties are accessed.
        /// @param name Member name.
        /// @param text Text copied into guest memory.
        /// @return True if both string creation and assignment succeed.
        bool SetMember(GPointer<Value> object, std::string_view name, std::string_view text);

        /// Creates a string through Apt's allocator.
        ///
        /// @param text Text copied into guest memory.
        /// @return The guest string Apt can collect once unreferenced, or null if staging, resolution or
        ///         allocation fails.
        GPointer<String> NewString(std::string_view text);

        /// Calls a method with text arguments and discards the script result.
        ///
        /// @tparam Arguments Types convertible to string views.
        /// @param target Clip path relative to level zero.
        /// @param method ActionScript method name.
        /// @param arguments Text arguments copied to guest storage for this call.
        /// @return True if the call ran, false if the routine is missing or argument staging fails.
        template <std::convertible_to<std::string_view>... Arguments>
        bool Call(std::string_view target, std::string_view method, const Arguments&... arguments)
        {
            const std::array<std::string_view, sizeof...(Arguments) + 2> texts = { target, method, std::string_view(arguments)... };
            std::array<GPointer<const char>, texts.size()> staged = {};
            if (!black::AptCallFunction || !Stage(texts, staged))
            {
                return false;
            }
            return CallFunction(staged, std::make_index_sequence<sizeof...(Arguments)>());
        }

        /// Invokes duplicateMovieClip and looks up the new sprite in its parent.
        ///
        /// @note Flash stores ActionScript depth @p depth as @p depth plus 16384.
        /// @param parent Object expected to contain the copy.
        /// @param target Source clip path from level zero.
        /// @param name New instance name.
        /// @param depth ActionScript depth of the copy.
        /// @return The borrowed sprite, or null if the parent is absent, the call fails or no sprite is found.
        GPointer<CIH> DuplicateClip(GPointer<CIH> parent, std::string_view target, std::string_view name, std::int32_t depth);

        /// Looks for a property on an object and its prototypes.
        ///
        /// @param object Script object whose properties are accessed.
        /// @param name Member name.
        /// @return The first borrowed value, or null after 16 tables or a missing object, table or member.
        static GPointer<Value> Member(GPointer<Value> object, std::string_view name);

        /// Invokes GetNativeHashVirtual for an ActionScript object.
        ///
        /// @param object Script object whose properties are accessed.
        /// @return The borrowed property table, or null for a null or undefined value or missing method or table.
        static GPointer<NativeHash> Members(GPointer<Value> object);

    private:
        /// Terminated string in guest memory used as a script argument.
        using Text = GPointer<const char>;

        /// Copies text arguments to a reusable guest buffer.
        ///
        /// @note The pointers remain valid until the next staging operation or destruction.
        /// @param texts Strings in call order.
        /// @param staged Output span with one slot per input.
        /// @return False if the strings and terminators exceed 65535 bytes together or the guest allocation
        ///         fails.
        bool Stage(std::span<const std::string_view> texts, std::span<Text> staged);

        /// Expands the staged arguments into AptCallFunction without requesting an unbounded result copy.
        ///
        /// @tparam Indices Zero-based positions in the argument pack.
        /// @param staged Target path, method and one string per index.
        /// @return True if title code returns normally.
        template <std::size_t... Indices>
        bool CallFunction(std::span<const Text> staged, std::index_sequence<Indices...>)
        {
            // It copies the result into result unbounded, so none is asked for.
            black::AptCallFunction(staged[0], staged[1], nullptr, static_cast<std::int32_t>(sizeof...(Indices)), staged[Indices + 2]...);
            return true;
        }

        NameTable names;                 ///< Persistent guest spellings used in property and variable access.
        GPointer<char> stage;            ///< Reusable guest allocation for arguments to the current call.
        std::uint32_t stageCapacity = 0; ///< Bytes available in the guest argument buffer.
    };
}
