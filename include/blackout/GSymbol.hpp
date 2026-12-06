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
    // such as "Allocator::malloc". Made and kept by a GSymbolTable, which holds it for as long
    // as the table lives: a reference to it stays valid even after the one who named it
    // stops. Neither copied nor moved; never changes.
    class GSymbol
    {
    public:
        GSymbol(std::string name, bjit::Address address, SymbolKind kind, const void* owner) :
            m_Name(std::move(name)),
            m_Address(address),
            m_Kind(kind),
            m_Owner(owner)
        {
        }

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

        const std::string m_Name;
        const bjit::Address m_Address;
        const SymbolKind m_Kind;
        // Who named it: the table itself, or a mod's view.
        const void* const m_Owner;
    };
}
