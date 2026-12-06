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
            if (symbol->resolve(code) && !define(this, symbol->name(), symbol->address(), symbol->kind()))
            {
                Logger::error("symbols: {} at {:#x} named twice", symbol->name(), symbol->address());
            }
        }
    }

    GSymbol* GSymbolTable::define(const void* owner, std::string_view name, bjit::Address address, SymbolKind kind)
    {
        if (name.empty() || address == 0)
        {
            return nullptr;
        }
        std::scoped_lock lock(m_Mutex);
        const auto named = m_ByName.find(name);
        const auto placed = m_ByAddress.find(address);
        if (named != m_ByName.end() || placed != m_ByAddress.end())
        {
            GSymbol* const existing = named != m_ByName.end() ? named->second : placed->second;
            const bool same = existing->m_Name == name && existing->m_Address == address && existing->m_Kind == kind;
            return same ? existing : nullptr;
        }
        GSymbol* const symbol = m_Symbols.emplace_back(std::make_unique<GSymbol>(std::string(name), address, kind, owner)).get();
        m_ByName.emplace(symbol->m_Name, symbol);
        m_ByAddress.emplace(address, symbol);
        return symbol;
    }

    GSymbol* GSymbolTable::find(std::string_view name) const
    {
        std::shared_lock lock(m_Mutex);
        const auto found = m_ByName.find(name);
        return found != m_ByName.end() ? found->second : nullptr;
    }

    GSymbol* GSymbolTable::at(bjit::Address address) const
    {
        std::shared_lock lock(m_Mutex);
        const auto found = m_ByAddress.find(address);
        return found != m_ByAddress.end() ? found->second : nullptr;
    }

    void GSymbolTable::withdraw(const void* owner)
    {
        std::scoped_lock lock(m_Mutex);
        std::erase_if(m_ByName, [owner](const auto& entry)
        {
            return entry.second->m_Owner == owner;
        });
        std::erase_if(m_ByAddress, [owner](const auto& entry)
        {
            return entry.second->m_Owner == owner;
        });
    }
}
