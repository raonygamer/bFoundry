#pragma once

#include "apt/AptCharacter.hpp"
#include "apt/Script.hpp"

#include <blackout/GPointer.hpp>
#include <blackout/GSymbol.hpp>

#include <cstdint>
#include <shared_mutex>
#include <string_view>
#include <unordered_map>

namespace blackout
{
    class HookGroup;
}

namespace blackout::ui
{
    // Text the runtime shows in the menus' text fields. A field shows the variable it is
    // bound to, and a variable "$NAME" is the game's string NAME, which the menus look up
    // in the game's string table by the hash of NAME. A binding gives a name of the
    // runtime's own a buffer of its own, which the table's lookup returns for its hash,
    // and binds the field to it: the field then shows what is written to the buffer.
    class TextBindings
    {
    public:
        // The longest text a buffer holds, with its terminator.
        static constexpr std::uint32_t Capacity = 256;

        struct Binding
        {
            GPointer<char> Buffer;
            GPointer<apt::TextInst> Field;

            explicit operator bool() const noexcept
            {
                return Buffer && Field;
            }
        };

        TextBindings() = default;
        TextBindings(const TextBindings&) = delete;
        TextBindings& operator=(const TextBindings&) = delete;
        ~TextBindings();

        // Hooks the table's lookup, which symbols names as StringTable::lookup; until it
        // has, nothing binds. The hook refers to the bindings, which must outlive it.
        bool hook(HookGroup& hooks, const GSymbolTable& symbols);

        // Finds the text field in clip, or the clips in it, that shows original, or the
        // first where original is empty, and binds it to name, "$" and the name: an empty
        // binding where there is none. On the title's thread.
        Binding bind(apt::Script& script, GPointer<apt::CIH> clip, std::string_view original, std::string_view name);

        // Shows text in a bound field, cut to Capacity, and has the field lay it out again
        // where it changed.
        static void write(Binding binding, std::string_view text);

        // The text field in clip, or the clips in it, that shows variable, or the first
        // where variable is empty; null where there is none.
        static GPointer<apt::CIH> field(GPointer<apt::CIH> clip, std::string_view variable);

        // The string ID the game looks a variable "$NAME" up by: the hash of NAME.
        static std::uint32_t stringID(std::string_view name) noexcept;

    private:
        // The table's lookup, thiscall: the string with an ID, or null.
        using Lookup = GPointer<const char>(std::uint32_t);

        GPointer<char> buffer(std::uint32_t id) const;

        mutable std::shared_mutex m_Mutex;
        std::unordered_map<std::uint32_t, GPointer<char>> m_Buffers;
        bool m_Hooked = false;
    };
}
