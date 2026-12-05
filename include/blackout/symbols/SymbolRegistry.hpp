#pragma once

#include <blackout/Export.hpp>

#include <blackout/GSymbol.hpp>

#include <cstddef>
#include <functional>
#include <memory>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace blackout::symbols
{
    // Every symbol defined, and each alias with who gave it, so that a mod's aliases go
    // when it stops. Symbols stay until the registry goes. Thread-safe.
    class BLACKOUT_API SymbolRegistry final : public GSymbolTable
    {
    public:
        using GSymbolTable::define;

        GSymbol* define(bjit::Address address, SymbolKind kind) override;

        bool addAlias(GSymbol& symbol, std::string_view alias) override
        {
            return addAlias(this, symbol, alias);
        }

        bool removeAlias(std::string_view alias) override
        {
            return removeAlias(this, alias);
        }

        GSymbol* find(std::string_view alias) const override;
        GSymbol* at(bjit::Address address) const override;

        bool addAlias(const void* owner, GSymbol& symbol, std::string_view alias);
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

        mutable std::shared_mutex m_Mutex;
        std::vector<std::unique_ptr<GSymbol>> m_Symbols;
        std::unordered_map<std::string, Alias, AliasHash, std::equal_to<>> m_Aliases;
        std::unordered_map<bjit::Address, GSymbol*> m_ByAddress;
    };

    // One owner's view of the registry: the aliases it gives are its own.
    class OwnedSymbols final : public GSymbolTable
    {
    public:
        using GSymbolTable::define;

        OwnedSymbols(SymbolRegistry& registry, const void* owner) noexcept :
            m_Registry(registry),
            m_Owner(owner)
        {
        }

        GSymbol* define(bjit::Address address, SymbolKind kind) override
        {
            return m_Registry.define(address, kind);
        }

        bool addAlias(GSymbol& symbol, std::string_view alias) override
        {
            return m_Registry.addAlias(m_Owner, symbol, alias);
        }

        bool removeAlias(std::string_view alias) override
        {
            return m_Registry.removeAlias(m_Owner, alias);
        }

        GSymbol* find(std::string_view alias) const override
        {
            return m_Registry.find(alias);
        }

        GSymbol* at(bjit::Address address) const override
        {
            return m_Registry.at(address);
        }

    private:
        SymbolRegistry& m_Registry;
        const void* m_Owner;
    };
}
