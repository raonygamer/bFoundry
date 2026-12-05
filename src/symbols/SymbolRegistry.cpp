#include "symbols/SymbolRegistry.hpp"

#include <iterator>

namespace blackout::symbols
{
    bool SymbolRegistry::define(const void* owner, std::string_view name, Symbol symbol)
    {
        if (name.empty() || symbol.Address == 0)
        {
            return false;
        }
        std::scoped_lock lock(m_Mutex);
        return m_Symbols.try_emplace(std::string(name), Entry{ owner, symbol }).second;
    }

    std::optional<Symbol> SymbolRegistry::find(std::string_view name) const
    {
        std::scoped_lock lock(m_Mutex);
        const auto found = m_Symbols.find(name);
        if (found == m_Symbols.end())
        {
            return std::nullopt;
        }
        return found->second.Value;
    }

    void SymbolRegistry::withdraw(const void* owner)
    {
        std::scoped_lock lock(m_Mutex);
        std::erase_if(m_Symbols, [owner](const auto& entry)
        {
            return entry.second.Owner == owner;
        });
    }
}
