#include <blackout/GSymbolTable.hpp>

#include <blackout/black/Black.hpp>
#include <blackout/game/CodeSearch.hpp>

#include <blackout/Logger.hpp>
#include <blackout/Title.hpp>

#include <mutex>

namespace blackout
{
    GSymbolTable::GSymbolTable(bjit::Recompiler& recompiler)
    {
        detail::initialize(recompiler);
        const game::CodeSearch code(recompiler);
        for (detail::ResolvedAddress* const symbol : black::symbols())
        {
            GSymbol* const defined = symbol->resolve(code) ? define(symbol->address(), symbol->kind()) : nullptr;
            if (symbol->address() != 0 && !(defined && addAlias(this, *defined, symbol->name())))
            {
                Logger::error("symbols: {} named twice", symbol->name());
            }
        }
    }

    GSymbol* GSymbolTable::define(bjit::Address address, SymbolKind kind)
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

    GSymbol* GSymbolTable::find(std::string_view alias) const
    {
        std::shared_lock lock(m_Mutex);
        const auto found = m_Aliases.find(alias);
        return found != m_Aliases.end() ? found->second.Symbol : nullptr;
    }

    GSymbol* GSymbolTable::at(bjit::Address address) const
    {
        std::shared_lock lock(m_Mutex);
        const auto found = m_ByAddress.find(address);
        return found != m_ByAddress.end() ? found->second : nullptr;
    }

    bool GSymbolTable::addAlias(const void* owner, GSymbol& symbol, std::string_view alias)
    {
        if (alias.empty())
        {
            return false;
        }
        std::scoped_lock lock(m_Mutex);
        // Only the table's own symbols, which its maps find.
        if (const auto found = m_ByAddress.find(symbol.address()); found == m_ByAddress.end() || found->second != &symbol)
        {
            return false;
        }
        if (!m_Aliases.try_emplace(std::string(alias), Alias{ &symbol, owner }).second)
        {
            return false;
        }
        std::scoped_lock aliases(symbol.m_Mutex);
        symbol.m_Aliases.emplace_back(alias);
        return true;
    }

    bool GSymbolTable::removeAlias(const void* owner, std::string_view alias)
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

    void GSymbolTable::withdraw(const void* owner)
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

    void GSymbolTable::eraseAlias(GSymbol& symbol, std::string_view alias)
    {
        std::scoped_lock lock(symbol.m_Mutex);
        std::erase(symbol.m_Aliases, alias);
    }
}
