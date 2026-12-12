#include <foundry/GSymbolTable.hpp>

#include <foundry/black/Black.hpp>
#include <foundry/game/CodeSearch.hpp>

#include <foundry/Logger.hpp>
#include <foundry/Title.hpp>

#include <functional>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <unordered_map>

namespace foundry
{
    struct GSymbolTable::Index
    {
        struct Entry
        {
            // To tell a dying symbol's entry from a newer one's.
            const GSymbol* Symbol;
            std::weak_ptr<GSymbol> Held;
        };

        struct NameHash
        {
            using is_transparent = void;

            std::size_t operator()(std::string_view name) const noexcept
            {
                return std::hash<std::string_view>{}(name);
            }
        };

        // The symbol an entry holds, where it is still held.
        template <typename Map, typename Key>
        static std::shared_ptr<GSymbol> held(const Map& map, const Key& key)
        {
            const auto found = map.find(key);
            return found != map.end() ? found->second.Held.lock() : nullptr;
        }

        mutable std::shared_mutex Mutex;
        std::unordered_map<std::string, Entry, NameHash, std::equal_to<>> ByName;
        std::unordered_map<bjit::guest::Address, Entry> ByAddress;
    };

    // A symbol's deleter: takes it out of the index as its last holder lets it go. Each
    // symbol keeps the index, so that it may outlive the table.
    class GSymbolTable::Release
    {
    public:
        explicit Release(std::shared_ptr<Index> index) noexcept :
            m_Index(std::move(index))
        {
        }

        void operator()(GSymbol* symbol) const
        {
            {
                std::scoped_lock lock(m_Index->Mutex);
                // Its name or address may be another's by now.
                if (const auto found = m_Index->ByName.find(symbol->m_Name); found != m_Index->ByName.end() && found->second.Symbol == symbol)
                {
                    m_Index->ByName.erase(found);
                }
                if (const auto found = m_Index->ByAddress.find(symbol->m_Address); found != m_Index->ByAddress.end() && found->second.Symbol == symbol)
                {
                    m_Index->ByAddress.erase(found);
                }
            }
            delete symbol;
        }

    private:
        std::shared_ptr<Index> m_Index;
    };

    GSymbolTable::GSymbolTable(bjit::guest::Machine& recompiler) :
        m_Index(std::make_shared<Index>())
    {
        detail::initialize(recompiler);
        const game::CodeSearch code(recompiler);
        for (detail::ResolvedAddress* const symbol : black::symbols())
        {
            if (!symbol->resolve(code))
            {
                continue;
            }
            if (std::shared_ptr<GSymbol> defined = define(symbol->name(), symbol->address(), symbol->kind()))
            {
                m_Game.push_back(std::move(defined));
            }
            else
            {
                Logger::error("symbols: {} at {:#x} named twice", symbol->name(), symbol->address());
            }
        }
    }

    std::shared_ptr<GSymbol> GSymbolTable::define(std::string_view name, bjit::guest::Address address, SymbolKind kind)
    {
        if (name.empty() || address == 0)
        {
            return nullptr;
        }
        // Before the lock, so that where it is let go last, its deleter runs after it.
        std::shared_ptr<GSymbol> existing = nullptr;
        std::scoped_lock lock(m_Index->Mutex);
        existing = Index::held(m_Index->ByName, name);
        if (!existing)
        {
            existing = Index::held(m_Index->ByAddress, address);
        }
        if (existing)
        {
            const bool same = existing->m_Name == name && existing->m_Address == address && existing->m_Kind == kind;
            return same ? existing : nullptr;
        }
        // An entry whose symbol is dying is replaced; its deleter leaves the new one.
        const std::shared_ptr<GSymbol> symbol = std::shared_ptr<GSymbol>(new GSymbol(std::string(name), address, kind), Release(m_Index));
        const Index::Entry entry = { symbol.get(), symbol };
        m_Index->ByName.insert_or_assign(symbol->m_Name, entry);
        m_Index->ByAddress.insert_or_assign(address, entry);
        return symbol;
    }

    std::shared_ptr<GSymbol> GSymbolTable::find(std::string_view name) const
    {
        std::shared_ptr<GSymbol> found = nullptr;
        {
            std::shared_lock lock(m_Index->Mutex);
            found = Index::held(m_Index->ByName, name);
        }
        return found;
    }

    std::shared_ptr<GSymbol> GSymbolTable::at(bjit::guest::Address address) const
    {
        std::shared_ptr<GSymbol> found = nullptr;
        {
            std::shared_lock lock(m_Index->Mutex);
            found = Index::held(m_Index->ByAddress, address);
        }
        return found;
    }
}
