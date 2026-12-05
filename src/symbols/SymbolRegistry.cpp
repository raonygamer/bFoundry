#include <blackout/symbols/SymbolRegistry.hpp>

#include <mutex>

namespace blackout::symbols
{
    GSymbol* SymbolRegistry::define(bjit::Address address, SymbolKind kind)
    {
        if (address == 0)
        {
            return nullptr;
        }
        std::scoped_lock lock(m_Mutex);
        if (const auto found = m_ByAddress.find(address); found != m_ByAddress.end())
        {
            return found->second->kind() == kind ? found->second : nullptr;
        }
        GSymbol* const symbol = m_Symbols.emplace_back(std::make_unique<GSymbol>(address, kind)).get();
        m_ByAddress.emplace(address, symbol);
        return symbol;
    }

    GSymbol* SymbolRegistry::find(std::string_view alias) const
    {
        std::shared_lock lock(m_Mutex);
        const auto found = m_Aliases.find(alias);
        return found != m_Aliases.end() ? found->second.Symbol : nullptr;
    }

    GSymbol* SymbolRegistry::at(bjit::Address address) const
    {
        std::shared_lock lock(m_Mutex);
        const auto found = m_ByAddress.find(address);
        return found != m_ByAddress.end() ? found->second : nullptr;
    }

    bool SymbolRegistry::addAlias(const void* owner, GSymbol& symbol, std::string_view alias)
    {
        if (alias.empty())
        {
            return false;
        }
        std::scoped_lock lock(m_Mutex);
        // Only the registry's own symbols, which its maps find.
        if (const auto found = m_ByAddress.find(symbol.address()); found == m_ByAddress.end() || found->second != &symbol)
        {
            return false;
        }
        if (!m_Aliases.try_emplace(std::string(alias), Alias{ &symbol, owner }).second)
        {
            return false;
        }
        appendAlias(symbol, std::string(alias));
        return true;
    }

    bool SymbolRegistry::removeAlias(const void* owner, std::string_view alias)
    {
        std::scoped_lock lock(m_Mutex);
        const auto found = m_Aliases.find(alias);
        if (found == m_Aliases.end() || found->second.Owner != owner)
        {
            return false;
        }
        eraseAlias(*found->second.Symbol, alias);
        m_Aliases.erase(found);
        return true;
    }

    void SymbolRegistry::withdraw(const void* owner)
    {
        std::scoped_lock lock(m_Mutex);
        for (auto it = m_Aliases.begin(); it != m_Aliases.end();)
        {
            if (it->second.Owner == owner)
            {
                eraseAlias(*it->second.Symbol, it->first);
                it = m_Aliases.erase(it);
            }
            else
            {
                ++it;
            }
        }
    }
}
