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
    /// Shared lookup state retained by each symbol's deleter so symbols may outlive the table.
    struct GSymbolTable::Index
    {
        /// Weak reference and identity of one definition in either lookup map.
        struct Entry
        {
            /// To tell a dying symbol's entry from a newer one's.
            const GSymbol* Symbol;
            std::weak_ptr<GSymbol> Held; ///< Lets lookups acquire ownership only while the symbol is live.
        };

        /// Allows lookups by borrowed name without constructing an owning string.
        struct NameHash
        {
            /// Enables heterogeneous lookup for string keys.
            using is_transparent = void;

            /// Hashes owned and borrowed names identically.
            ///
            /// @param name Symbol name to probe.
            /// @return Hash of the name's bytes.
            std::size_t operator()(std::string_view name) const noexcept
            {
                return std::hash<std::string_view>{}(name);
            }
        };

        /// Pins a symbol under the index lock.
        ///
        /// @tparam Map Name or address map.
        /// @tparam Key Lookup type accepted by the map.
        /// @param map Locked index to search.
        /// @param key Symbol name or guest address.
        /// @return Shared ownership or null if absent or already being destroyed.
        template <typename Map, typename Key>
        static std::shared_ptr<GSymbol> Held(const Map& map, const Key& key)
        {
            const auto found = map.find(key);
            return found != map.end() ? found->second.Held.lock() : nullptr;
        }

        mutable std::shared_mutex Mutex; ///< Protects both maps as one index.
        /// Definitions keyed by the full symbol spelling.
        std::unordered_map<std::string, Entry, NameHash, std::equal_to<>> ByName;
        std::unordered_map<bjit::guest::Address, Entry> ByAddress; ///< Definitions keyed by nonzero title address.
    };

    /// A symbol's deleter: takes it out of the index as its last holder lets it go. Each symbol keeps the index,
    /// so that it may outlive the table.
    class GSymbolTable::Release
    {
    public:
        /// Retains the maps until the last holder releases its symbol.
        ///
        /// @param sharedIndex Index in which this symbol was registered.
        explicit Release(std::shared_ptr<Index> sharedIndex) noexcept :
            index(std::move(sharedIndex))
        {
        }

        /// Removes entries still referring to the dying symbol before deleting it.
        ///
        /// @param symbol Last holder's object, possibly superseded in one or both maps.
        void operator()(GSymbol* symbol) const
        {
            {
                std::scoped_lock lock(index->Mutex);
                // Its name or address may be another's by now.
                if (const auto found = index->ByName.find(symbol->name); found != index->ByName.end() && found->second.Symbol == symbol)
                {
                    index->ByName.erase(found);
                }
                if (const auto found = index->ByAddress.find(symbol->address); found != index->ByAddress.end() && found->second.Symbol == symbol)
                {
                    index->ByAddress.erase(found);
                }
            }
            delete symbol;
        }

    private:
        std::shared_ptr<Index> index; ///< Keeps the maps alive even if the table was destroyed first.
    };

    GSymbolTable::GSymbolTable(bjit::guest::Machine& machine) :
        index(std::make_shared<Index>())
    {
        detail::Initialize(machine);
        const game::CodeSearch code(machine);
        for (detail::ResolvedAddress* const symbol : black::GetSymbols())
        {
            if (!symbol->Resolve(code))
            {
                continue;
            }
            if (std::shared_ptr<GSymbol> defined = Define(symbol->GetName(), symbol->GetAddress(), symbol->GetKind()))
            {
                game.push_back(std::move(defined));
            }
            else
            {
                Logger::Error("symbols: {} at {:#x} named twice", symbol->GetName(), symbol->GetAddress());
            }
        }
    }

    std::shared_ptr<GSymbol> GSymbolTable::Define(std::string_view name, bjit::guest::Address address, SymbolKind kind)
    {
        if (name.empty() || address == 0)
        {
            return nullptr;
        }
        // Before the lock, so that where it is let go last, its deleter runs after it.
        std::shared_ptr<GSymbol> existing = nullptr;
        std::scoped_lock lock(index->Mutex);
        existing = Index::Held(index->ByName, name);
        if (!existing)
        {
            existing = Index::Held(index->ByAddress, address);
        }
        if (existing)
        {
            const bool same = existing->name == name && existing->address == address && existing->kind == kind;
            return same ? existing : nullptr;
        }
        // An entry whose symbol is dying is replaced; its deleter leaves the new one.
        const std::shared_ptr<GSymbol> symbol = std::shared_ptr<GSymbol>(new GSymbol(std::string(name), address, kind), Release(index));
        const Index::Entry entry = { symbol.get(), symbol };
        index->ByName.insert_or_assign(symbol->name, entry);
        index->ByAddress.insert_or_assign(address, entry);
        return symbol;
    }

    std::shared_ptr<GSymbol> GSymbolTable::Find(std::string_view name) const
    {
        std::shared_ptr<GSymbol> found = nullptr;
        {
            std::shared_lock lock(index->Mutex);
            found = Index::Held(index->ByName, name);
        }
        return found;
    }

    std::vector<std::pair<bjit::guest::Address, std::string>> GSymbolTable::Functions() const
    {
        std::vector<std::pair<bjit::guest::Address, std::string>> functions;
        std::shared_lock lock(index->Mutex);
        for (const auto& [address, entry] : index->ByAddress)
        {
            // Release removes both indexes under an exclusive lock before deleting the symbol.
            if (!entry.Held.expired() && entry.Symbol->GetKind() == SymbolKind::Function)
            {
                functions.emplace_back(address, entry.Symbol->GetName());
            }
        }
        return functions;
    }

    std::shared_ptr<GSymbol> GSymbolTable::At(bjit::guest::Address address) const
    {
        std::shared_ptr<GSymbol> found = nullptr;
        {
            std::shared_lock lock(index->Mutex);
            found = Index::Held(index->ByAddress, address);
        }
        return found;
    }
}
