#pragma once

#include <blackout/Symbols.hpp>

#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>

namespace blackout::symbols
{
    // Every symbol defined, by name, with who defined it, so that a mod's names go when it
    // stops. Thread-safe.
    class SymbolRegistry
    {
    public:
        bool define(const void* owner, std::string_view name, Symbol symbol);
        std::optional<Symbol> find(std::string_view name) const;
        // Removes the names owner gave.
        void withdraw(const void* owner);

    private:
        struct Entry
        {
            const void* Owner;
            Symbol Value;
        };

        mutable std::mutex m_Mutex;
        std::map<std::string, Entry, std::less<>> m_Symbols;
    };

    // One owner's view of the registry: the names it gives are its own.
    class OwnedSymbols final : public SymbolTable
    {
    public:
        OwnedSymbols(SymbolRegistry& registry, const void* owner) noexcept :
            m_Registry(registry),
            m_Owner(owner)
        {
        }

        bool define(std::string_view name, Symbol symbol) override
        {
            return m_Registry.define(m_Owner, name, symbol);
        }

        std::optional<Symbol> find(std::string_view name) const override
        {
            return m_Registry.find(name);
        }

    private:
        SymbolRegistry& m_Registry;
        const void* m_Owner;
    };
}
