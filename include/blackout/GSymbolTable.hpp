#pragma once

#include <blackout/Export.hpp>

#include <blackout/GFunction.hpp>
#include <blackout/GSymbol.hpp>

#include <bjit/Memory.hpp>

#include <cstddef>
#include <functional>
#include <memory>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace bjit
{
    class Recompiler;
}

namespace blackout
{
    // The game's symbols: one GSymbol for each address named, found by any of its aliases
    // or by its address, at once, and who gave each alias. The runtime makes it first, and
    // it finds the game's functions in namespace black, each where the game's code shows it
    // is there, and names those it finds as its own; mods look them up, and name what they
    // find themselves for each other through a View. An alias stays until the one who gave
    // it removes it or stops; the symbol stays as long as the table. Thread-safe.
    class BLACKOUT_API GSymbolTable
    {
    public:
        class View;

        // Binds the runtime's guest types to recompiler, then finds and names the game.
        explicit GSymbolTable(bjit::Recompiler& recompiler);
        GSymbolTable(const GSymbolTable&) = delete;
        GSymbolTable& operator=(const GSymbolTable&) = delete;

        // The symbol at address, made where there is none. Null where address is 0, or
        // the symbol there is of another kind.
        GSymbol* define(bjit::Address address, SymbolKind kind);

        // The symbol with alias, or null.
        GSymbol* find(std::string_view alias) const;

        // The symbol at address, or null.
        GSymbol* at(bjit::Address address) const;

        // The function with alias, or null.
        template <typename Signature>
        GFunction<Signature> function(std::string_view alias) const
        {
            const GSymbol* const symbol = find(alias);
            return symbol ? symbol->function<Signature>() : nullptr;
        }

        // Gives symbol, one of the table's, another alias, as owner's. False where alias is
        // empty or another symbol has it.
        bool addAlias(const void* owner, GSymbol& symbol, std::string_view alias);

        // Takes back an alias owner gave. False where no symbol has it, or another gave it.
        bool removeAlias(const void* owner, std::string_view alias);

        // Takes back the aliases owner gave.
        void withdraw(const void* owner);

    private:
        struct Alias
        {
            GSymbol* Symbol;
            const void* Owner;
        };

        struct AliasHash
        {
            using is_transparent = void;

            std::size_t operator()(std::string_view alias) const noexcept
            {
                return std::hash<std::string_view>{}(alias);
            }
        };

        // Its aliases change only through the table that holds it.
        static void eraseAlias(GSymbol& symbol, std::string_view alias);

        mutable std::shared_mutex m_Mutex;
        std::vector<std::unique_ptr<GSymbol>> m_Symbols;
        std::unordered_map<std::string, Alias, AliasHash, std::equal_to<>> m_Aliases;
        std::unordered_map<bjit::Address, GSymbol*> m_ByAddress;
    };

    // A table as one owner sees it: a mod, whose aliases the runtime takes back as it
    // stops. Looks up as the table does; the aliases it gives are the owner's.
    class GSymbolTable::View
    {
    public:
        View(GSymbolTable& table, const void* owner) noexcept :
            m_Table(table),
            m_Owner(owner)
        {
        }

        GSymbol* define(bjit::Address address, SymbolKind kind)
        {
            return m_Table.define(address, kind);
        }

        // The symbol at address, made where there is none, with alias. Null where it
        // cannot be made, or alias is empty or another symbol's.
        GSymbol* define(std::string_view alias, bjit::Address address, SymbolKind kind)
        {
            GSymbol* const symbol = define(address, kind);
            return symbol && addAlias(*symbol, alias) ? symbol : nullptr;
        }

        bool addAlias(GSymbol& symbol, std::string_view alias)
        {
            return m_Table.addAlias(m_Owner, symbol, alias);
        }

        bool removeAlias(std::string_view alias)
        {
            return m_Table.removeAlias(m_Owner, alias);
        }

        GSymbol* find(std::string_view alias) const
        {
            return m_Table.find(alias);
        }

        GSymbol* at(bjit::Address address) const
        {
            return m_Table.at(address);
        }

        template <typename Signature>
        GFunction<Signature> function(std::string_view alias) const
        {
            return m_Table.function<Signature>(alias);
        }

    private:
        GSymbolTable& m_Table;
        const void* m_Owner;
    };
}
