#pragma once

#include <foundry/GFunction.hpp>
#include <foundry/GPointer.hpp>
#include <foundry/SymbolKind.hpp>

#include <bjit/guest/Memory.hpp>

#include <cstdint>
#include <string>
#include <utility>

namespace foundry
{
    /// Immutable name, address and kind shared by the runtime and mods.
    ///
    /// GSymbolTable indexes each symbol, such as `Allocator::malloc`, for as long as any owner holds its shared
    /// pointer. The last release removes both the name and address.
    class GSymbol
    {
    public:
        /// Keeps one identity per registered symbol.
        GSymbol(const GSymbol&) = delete;
        /// Prevents replacement of an indexed symbol.
        GSymbol& operator=(const GSymbol&) = delete;

        /// Reads the symbol table key.
        ///
        /// @return Reference to the name, valid for the symbol's lifetime.
        const std::string& GetName() const noexcept
        {
            return name;
        }

        /// Retrieves the mapped location.
        ///
        /// @return Title address in the running release.
        bjit::guest::Address GetAddress() const noexcept
        {
            return address;
        }

        /// Distinguishes callable entries from data.
        ///
        /// @return Kind recorded at definition.
        SymbolKind GetKind() const noexcept
        {
            return kind;
        }

        /// Interprets a code symbol with a caller-supplied signature.
        ///
        /// @tparam Signature Signature matching the title function's ABI.
        /// @return Typed function or null for a data symbol.
        template <typename Signature>
        GFunction<Signature> GetFunction() const noexcept
        {
            return GFunction<Signature>(kind == SymbolKind::Function ? address : 0);
        }

        /// Wraps the address without dereferencing it.
        ///
        /// @tparam T Type to associate with the location.
        /// @return Non-owning pointer into title memory.
        template <typename T>
        GPointer<T> GetPointer() const noexcept
        {
            return GPointer<T>(address);
        }

    private:
        /// Restricts symbol construction to the table that enforces uniqueness.
        friend class GSymbolTable;

        /// Takes ownership of a validated symbol name.
        ///
        /// @param symbolName Name unique in the table.
        /// @param location Address in the running release.
        /// @param symbolKind Classification as code or data.
        GSymbol(std::string symbolName, bjit::guest::Address location, SymbolKind symbolKind) :
            name(std::move(symbolName)),
            address(location),
            kind(symbolKind)
        {
        }

        const std::string name;             ///< Owned lookup key.
        const bjit::guest::Address address; ///< Address used for reverse lookup.
        const SymbolKind kind;              ///< Whether this entry denotes callable code.
    };
}
