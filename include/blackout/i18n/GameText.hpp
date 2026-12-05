#pragma once

#include <blackout/Export.hpp>

#include <blackout/GPointer.hpp>
#include <blackout/GSymbol.hpp>

#include <array>
#include <atomic>
#include <cstdint>
#include <forward_list>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace blackout
{
    class HookGroup;
}

namespace blackout::i18n
{
    class Catalog;

    // The game's own strings, which it looks up in its string table by ID: what the runtime
    // shows in their place. One hook on the lookup serves them all. An ID may show a key's
    // text in the language shown, or a text of the runtime's, or a buffer the runtime writes,
    // or the game's own string as a rule rewrites it. Bound before the title runs, but for
    // buffers, which are bound on the title's thread; looked up on the title's threads.
    class BLACKOUT_API GameText
    {
    public:
        // How an ID's string is rewritten: Argument, where there is one, gives what the
        // rewrite depends on for the ID, none shown where it gives nothing; Format makes the
        // string shown from the game's and that.
        struct Substitution
        {
            std::function<std::string_view(std::uint32_t id)> Argument;
            std::function<std::string(std::string_view original, std::string_view argument)> Format;
        };

        explicit GameText(const Catalog& catalog) noexcept :
            m_Catalog(catalog)
        {
        }

        GameText(const GameText&) = delete;
        GameText& operator=(const GameText&) = delete;
        ~GameText();

        // Hooks the table's lookup, which symbols names as StringTable::lookup; until it has,
        // nothing is shown in place of the game's strings.
        bool hook(HookGroup& hooks, const GSymbolTable& symbols);

        bool hooked() const noexcept
        {
            return m_Hooked;
        }

        // Shows key's text, in the language shown, in place of the game's string id, where
        // the game has one: false where id is bound already.
        bool bind(std::uint32_t id, std::string key);
        // Shows text in place of string id, whether the game has one or not.
        bool bindLiteral(std::uint32_t id, std::string text);
        bool bindSubstitution(std::span<const std::uint32_t> ids, Substitution substitution);

        // A buffer of capacity bytes, empty at first, shown in place of string id: the same
        // one each time id is asked for, which outlives the title; null where id is bound
        // otherwise, or the memory is out.
        GPointer<char> buffer(std::uint32_t id, std::uint32_t capacity);

    private:
        struct Buffer
        {
            std::uint32_t ID;
            std::uint32_t Capacity;
            GPointer<char> Text;
            const Buffer* Next;
        };

        struct BoundSubstitution
        {
            Substitution Rule;
            std::string Source;
            std::string Argument;
            GPointer<const char> Text;
            std::uint64_t Revision = 0;
        };

        struct Row
        {
            std::optional<BoundSubstitution> Expansion;
            std::string Key;
            std::optional<std::string> Literal;
            std::atomic<std::uint64_t> Revision = 0;
            std::atomic<std::uint32_t> Text = 0;
        };

        // What is shown for id in place of original, the game's string; original where none.
        GPointer<const char> lookup(std::uint32_t id, GPointer<const char> original);
        GPointer<const char> text(Row& row);
        GPointer<const char> substitute(std::uint32_t id, BoundSubstitution& row, GPointer<const char> original);
        // value, in title memory, kept for as long as the strings are.
        GPointer<const char> store(const std::string& value);

        const Catalog& m_Catalog;
        bool m_Hooked = false;
        std::map<std::uint32_t, Row> m_Rows;
        std::mutex m_Mutex;
        std::map<std::string, GPointer<char>, std::less<>> m_Strings;
        // The buffers, by ID modulo the buckets: lists the lookup reads without a lock.
        std::forward_list<Buffer> m_Buffers;
        std::array<std::atomic<const Buffer*>, 256> m_Buckets = {};
    };
}
