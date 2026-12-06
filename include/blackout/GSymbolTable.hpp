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
    // The game's symbols: one GSymbol for each address named, by its one name, found at once
    // by its name or its address. The runtime makes it first, and it finds the game's
    // functions in namespace black, each where the game's code shows it is there, and names
    // those it finds as they are named there; mods look them up, and name what they find
    // themselves for each other through a View. A mod's symbols leave the table as it stops,
    // though the table keeps them alive while it lives. Thread-safe.
    class BLACKOUT_API GSymbolTable
    {
    public:
        class View;

        // Binds the runtime's guest types to recompiler, then finds and names the game.
        explicit GSymbolTable(bjit::Recompiler& recompiler);
        GSymbolTable(const GSymbolTable&) = delete;
        GSymbolTable& operator=(const GSymbolTable&) = delete;

        // Names what is at address, as owner's. The symbol so named; the one there already
        // where it has that name, address and kind; otherwise null, where name is empty,
        // address is 0, or either is another symbol's.
        GSymbol* define(const void* owner, std::string_view name, bjit::Address address, SymbolKind kind);

        // The symbol named name, or null.
        GSymbol* find(std::string_view name) const;

        // The symbol at address, or null.
        GSymbol* at(bjit::Address address) const;

        // The function named name, or null.
        template <typename Signature>
        GFunction<Signature> function(std::string_view name) const
        {
            const GSymbol* const symbol = find(name);
            return symbol ? symbol->function<Signature>() : nullptr;
        }

        // Takes the symbols owner named out of the table.
        void withdraw(const void* owner);

    private:
        struct NameHash
        {
            using is_transparent = void;

            std::size_t operator()(std::string_view name) const noexcept
            {
                return std::hash<std::string_view>{}(name);
            }
        };

        mutable std::shared_mutex m_Mutex;
        // Every symbol named while the table lives, withdrawn or not.
        std::vector<std::unique_ptr<GSymbol>> m_Symbols;
        std::unordered_map<std::string, GSymbol*, NameHash, std::equal_to<>> m_ByName;
        std::unordered_map<bjit::Address, GSymbol*> m_ByAddress;
    };

    // A table as one owner sees it: a mod, whose symbols the runtime withdraws as it stops.
    // Looks up as the table does; the symbols it names are the owner's.
    class GSymbolTable::View
    {
    public:
        View(GSymbolTable& table, const void* owner) noexcept :
            m_Table(table),
            m_Owner(owner)
        {
        }

        GSymbol* define(std::string_view name, bjit::Address address, SymbolKind kind)
        {
            return m_Table.define(m_Owner, name, address, kind);
        }

        GSymbol* find(std::string_view name) const
        {
            return m_Table.find(name);
        }

        GSymbol* at(bjit::Address address) const
        {
            return m_Table.at(address);
        }

        template <typename Signature>
        GFunction<Signature> function(std::string_view name) const
        {
            return m_Table.function<Signature>(name);
        }

    private:
        GSymbolTable& m_Table;
        const void* m_Owner;
    };
}
