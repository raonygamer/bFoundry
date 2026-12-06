#pragma once

#include <blackout/GFunction.hpp>
#include <blackout/GPointer.hpp>
#include <blackout/SymbolKind.hpp>

#include <bjit/Memory.hpp>

#include <cstdint>
#include <string>
#include <utility>

namespace blackout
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

        const std::string& name() const noexcept
        {
            return m_Name;
        }

        bjit::Address address() const noexcept
        {
            return m_Address;
        }

        SymbolKind kind() const noexcept
        {
            return m_Kind;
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

        GSymbol(std::string name, bjit::Address address, SymbolKind kind) :
            m_Name(std::move(name)),
            m_Address(address),
            m_Kind(kind)
        {
        }

        const std::string m_Name;
        const bjit::Address m_Address;
        const SymbolKind m_Kind;
    };
}
