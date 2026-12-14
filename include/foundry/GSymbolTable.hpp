#pragma once

#include <foundry/Export.hpp>

#include <foundry/GFunction.hpp>
#include <foundry/GSymbol.hpp>

#include <bjit/guest/Memory.hpp>

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bjit::guest
{
    class Machine;
}

namespace foundry
{
    /// Thread-safe registry of title symbols by unique name and address.
    ///
    /// At startup the runtime names and holds entries from namespace black whose code checks pass. Mods may look
    /// up those entries and define others for as long as they want to share them. Each name and address belongs
    /// to one symbol at a time. Shared symbols may outlive the table.
    class FOUNDRY_API GSymbolTable
    {
    public:
        /// Binds the runtime guest types to the machine and registers the known title symbols.
        ///
        /// @param machine Machine running the title that remains alive for the runtime's calls.
        explicit GSymbolTable(bjit::guest::Machine& machine);
        /// Keeps a single registry for this runtime.
        GSymbolTable(const GSymbolTable&) = delete;
        /// Prevents replacement of a live registry.
        GSymbolTable& operator=(const GSymbolTable&) = delete;

        /// Shares an existing exact match or registers a new symbol until its last holder releases it.
        ///
        /// @param name Unique name to copy.
        /// @param address Address in the running release.
        /// @param kind Function or data classification.
        /// @return Shared symbol or null for an empty name, zero address or conflicting definition.
        std::shared_ptr<GSymbol> Define(std::string_view name, bjit::guest::Address address, SymbolKind kind);

        /// Acquires a symbol by name.
        ///
        /// @param name Exact lookup key.
        /// @return Shared symbol, or null for an unknown name.
        std::shared_ptr<GSymbol> Find(std::string_view name) const;

        /// Acquires a symbol by location.
        ///
        /// @param address Address in the active release.
        /// @return Shared symbol, or null for an unknown address.
        std::shared_ptr<GSymbol> At(bjit::guest::Address address) const;

        /// @return Snapshot of the live callable names and guest addresses. Does not prolong mod ownership.
        std::vector<std::pair<bjit::guest::Address, std::string>> Functions() const;

        /// Looks up a callable entry by name.
        ///
        /// @tparam Signature Signature matching the title calling convention.
        /// @param name Exact symbol name.
        /// @return Typed address or null if absent or a data symbol.
        template <typename Signature>
        GFunction<Signature> Function(std::string_view name) const
        {
            const std::shared_ptr<GSymbol> symbol = Find(name);
            return symbol ? symbol->GetFunction<Signature>() : nullptr;
        }

    private:
        struct Index;
        class Release;

        /// Lookup state shared with symbols so the last holder can withdraw an entry.
        std::shared_ptr<Index> index;
        /// Runtime's strong references to the symbols it found at startup.
        std::vector<std::shared_ptr<GSymbol>> game;
    };
}
