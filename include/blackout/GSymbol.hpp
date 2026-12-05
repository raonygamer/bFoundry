#pragma once

#include <blackout/GFunction.hpp>
#include <blackout/GPointer.hpp>

#include <bjit/Memory.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <vector>

namespace blackout
{
    enum class SymbolKind : std::uint8_t
    {
        // Code, which may be hooked and called.
        Function,
        // Anything else: a variable, a table, a constant.
        Data,
    };

    // Something in the game, at its address in the release being run, and the aliases it
    // is known by, such as "CRT::malloc". Made and kept by a GSymbolTable, which holds it
    // for as long as the table lives: a reference to it stays valid, while its aliases
    // change as the runtime and the mods add and remove them. Neither copied nor moved.
    // Thread-safe.
    class GSymbol
    {
    public:
        GSymbol(bjit::Address address, SymbolKind kind) noexcept :
            m_Address(address),
            m_Kind(kind)
        {
        }

        GSymbol(const GSymbol&) = delete;
        GSymbol& operator=(const GSymbol&) = delete;

        bjit::Address address() const noexcept
        {
            return m_Address;
        }

        SymbolKind kind() const noexcept
        {
            return m_Kind;
        }

        // The name it has by its address alone, as disassemblers give it: "sub_000A1E2F".
        std::string name() const
        {
            return std::format("sub_{:08X}", m_Address);
        }

        // Its index'th alias, in the order they were given, or empty where it has fewer.
        std::string alias(std::size_t index = 0) const
        {
            std::shared_lock lock(m_Mutex);
            return index < m_Aliases.size() ? m_Aliases[index] : std::string();
        }

        // Its aliases, in the order they were given.
        std::vector<std::string> aliases() const
        {
            std::shared_lock lock(m_Mutex);
            return m_Aliases;
        }

        bool hasAlias(std::string_view alias) const
        {
            std::shared_lock lock(m_Mutex);
            return std::ranges::find(m_Aliases, alias) != m_Aliases.end();
        }

        // The function it is, or null where it is data.
        template <typename Signature>
        GFunction<Signature> function() const noexcept
        {
            return GFunction<Signature>(m_Kind == SymbolKind::Function ? m_Address : 0);
        }

        // Where it is, as a pointer to T.
        template <typename T>
        GPointer<T> pointer() const noexcept
        {
            return GPointer<T>(m_Address);
        }

    private:
        friend class GSymbolTable;

        const bjit::Address m_Address;
        const SymbolKind m_Kind;
        mutable std::shared_mutex m_Mutex;
        std::vector<std::string> m_Aliases;
    };

    // The game's symbols: one GSymbol for each address named, found by any of its aliases
    // or by its address, at once. The runtime names what it knows of the game, where the
    // game's code shows it is there; mods look them up, and name what they find themselves
    // for each other. An alias stays until the one who gave it removes it or stops; the
    // symbol stays as long as the table. Thread-safe.
    class GSymbolTable
    {
    public:
        virtual ~GSymbolTable() = default;

        // The symbol at address, made where there is none. Null where address is 0, or
        // the symbol there is of another kind.
        virtual GSymbol* define(bjit::Address address, SymbolKind kind) = 0;

        // Gives symbol another alias. False where alias is empty or another symbol has it.
        virtual bool addAlias(GSymbol& symbol, std::string_view alias) = 0;

        // Takes an alias back. False where no symbol has it, or it was given by another
        // owner: the runtime, or another mod.
        virtual bool removeAlias(std::string_view alias) = 0;

        // The symbol with alias, or null.
        virtual GSymbol* find(std::string_view alias) const = 0;

        // The symbol at address, or null.
        virtual GSymbol* at(bjit::Address address) const = 0;

        // The symbol at address, made where there is none, with alias. Null where it
        // cannot be made, or alias is empty or another symbol's.
        GSymbol* define(std::string_view alias, bjit::Address address, SymbolKind kind)
        {
            GSymbol* const symbol = define(address, kind);
            return symbol && addAlias(*symbol, alias) ? symbol : nullptr;
        }

        // The function with alias, or null.
        template <typename Signature>
        GFunction<Signature> function(std::string_view alias) const
        {
            const GSymbol* const symbol = find(alias);
            return symbol ? symbol->function<Signature>() : nullptr;
        }

    protected:
        // For tables: the symbol's aliases change only through the table that holds it.
        static void appendAlias(GSymbol& symbol, std::string alias)
        {
            std::scoped_lock lock(symbol.m_Mutex);
            symbol.m_Aliases.push_back(std::move(alias));
        }

        static void eraseAlias(GSymbol& symbol, std::string_view alias)
        {
            std::scoped_lock lock(symbol.m_Mutex);
            std::erase(symbol.m_Aliases, alias);
        }
    };
}
