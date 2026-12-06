#pragma once

#include <blackout/GFunction.hpp>
#include <blackout/GPointer.hpp>

#include <bjit/Memory.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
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
    // is known by, such as "Allocator::malloc". Made and kept by a GSymbolTable, which holds it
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
}
