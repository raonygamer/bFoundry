#pragma once

#include <foundry/Export.hpp>

#include <foundry/GFunction.hpp>
#include <foundry/GSymbol.hpp>

#include <bjit/guest/Memory.hpp>

#include <memory>
#include <string_view>
#include <vector>

namespace bjit::guest
{
    class Machine;
}

namespace foundry
{
    // The game's symbols, each found at once by its name or its address while anyone holds
    // it. The runtime makes it first, and it finds the game's functions in namespace black,
    // each where the game's code shows it is there, and names and holds those it finds as
    // they are named there; mods look them up, and name what they find themselves for each
    // other, holding what they name for as long as they offer it. A name and an address are
    // each one symbol's at a time. Thread-safe; symbols may outlive it.
    class FOUNDRY_API GSymbolTable
    {
    public:
        // Binds the runtime's guest types to recompiler, then finds and names the game.
        explicit GSymbolTable(bjit::guest::Machine& recompiler);
        GSymbolTable(const GSymbolTable&) = delete;
        GSymbolTable& operator=(const GSymbolTable&) = delete;

        // Names what is at address: the symbol so named, or the one held there already
        // where it has that name, address and kind; otherwise null, where name is empty,
        // address is 0, or either is another symbol's.
        std::shared_ptr<GSymbol> define(std::string_view name, bjit::guest::Address address, SymbolKind kind);

        // The symbol named name, or null.
        std::shared_ptr<GSymbol> find(std::string_view name) const;

        // The symbol at address, or null.
        std::shared_ptr<GSymbol> at(bjit::guest::Address address) const;

        // The function named name, or null.
        template <typename Signature>
        GFunction<Signature> function(std::string_view name) const
        {
            const std::shared_ptr<GSymbol> symbol = find(name);
            return symbol ? symbol->function<Signature>() : nullptr;
        }

    private:
        struct Index;
        class Release;

        // Shared with each symbol, whose last holder takes it out.
        std::shared_ptr<Index> m_Index;
        // The game's, which the runtime names.
        std::vector<std::shared_ptr<GSymbol>> m_Game;
    };
}
