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
    // Something in the game, at its address in the release being run, by its one name,
    // such as "Allocator::malloc". Made by a GSymbolTable and held through shared_ptr: it
    // stays in the table, found by its name and address, for as long as anyone holds it,
    // the runtime or any mod, and leaves it as the last lets it go. Never changes.
    class GSymbol
    {
    public:
        GSymbol(const GSymbol&) = delete;
        GSymbol& operator=(const GSymbol&) = delete;

        const std::string& GetName() const noexcept
        {
            return name;
        }

        bjit::guest::Address GetAddress() const noexcept
        {
            return address;
        }

        SymbolKind GetKind() const noexcept
        {
            return kind;
        }

        // The function it is, or null where it is data.
        template <typename Signature>
        GFunction<Signature> GetFunction() const noexcept
        {
            return GFunction<Signature>(kind == SymbolKind::Function ? address : 0);
        }

        // Where it is, as a pointer to T.
        template <typename T>
        GPointer<T> GetPointer() const noexcept
        {
            return GPointer<T>(address);
        }

    private:
        friend class GSymbolTable;

        GSymbol(std::string symbolName, bjit::guest::Address location, SymbolKind symbolKind) :
            name(std::move(symbolName)),
            address(location),
            kind(symbolKind)
        {
        }

        const std::string name;
        const bjit::guest::Address address;
        const SymbolKind kind;
    };
}
