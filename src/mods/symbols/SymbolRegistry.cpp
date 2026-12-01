#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define BLACK_MOD_HOST
#include "SymbolRegistry.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <stdexcept>

namespace mods
{
    const BlackSymbol* SymbolRegistry::legacySymbol(const char* name) const
    {
        if (!name)
            return nullptr;
        auto it = m_Names.find(name);
        return it == m_Names.end() ? nullptr : &it->second;
    }

    void SymbolRegistry::add(const std::string& name, uint32_t va)
    {
        auto [it, inserted] = m_Names.try_emplace(name);
        if (inserted)
            it->second = { it->first.c_str(), va, m_Functions.contains(va) };
    }

    void SymbolRegistry::build(const blackout::RuntimeGuest& guest)
    {
        guest.VisitSymbols(this, [](void* context, const char* name, uint32_t address, blackout::GuestFunction function)
        {
            auto& registry = *static_cast<SymbolRegistry*>(context);
            if (function)
                registry.m_Functions.emplace(address, reinterpret_cast<void*>(function));
            registry.add(name, address);
        });
        for (const auto& [name, symbol] : m_Names)
        {
            m_Symbols.push_back(symbol);
            m_PublicSymbols.push_back({ symbol.name, symbol.guest_address, symbol.is_function });
        }
    }

    BlackGuestFn SymbolRegistry::resolve(uint32_t va) const
    {
        auto it = m_Functions.find(va);
        return it == m_Functions.end() ? nullptr : reinterpret_cast<BlackGuestFn>(it->second);
    }

    const blackout::Symbol* SymbolRegistry::find(const char* name) const
    {
        if (!name)
            return nullptr;
        auto it = std::lower_bound(m_PublicSymbols.begin(), m_PublicSymbols.end(), name, [](const auto& symbol, const char* key)
        {
            return std::strcmp(symbol.Name, key) < 0;
        });
        if (it != m_PublicSymbols.end() && std::strcmp(it->Name, name) == 0)
            return &*it;
        return m_Aliases.find(name);
    }

    bool SymbolRegistry::registerAlias(void* owner, blackout::Handle handle, const char* name, const char* mangledName, std::uint32_t address)
    {
        return resolve(address) && !legacySymbol(name) && !legacySymbol(mangledName) &&
               m_Aliases.add(owner, handle, name, address, mangledName);
    }
}
