#pragma once

#include <foundry/Export.hpp>

#include <foundry/arsenal/AmmoType.hpp>

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace foundry::arsenal
{
    /// Numbers the kinds registered after the title's own.
    class FOUNDRY_API AmmoCatalog
    {
    public:
        /// @param firstKind Number of the first kind added.
        /// @param mostKinds Most kinds that can be added.
        AmmoCatalog(std::uint32_t firstKind, std::uint32_t mostKinds) noexcept :
            first(firstKind),
            capacity(mostKinds)
        {
        }

        /// @param type Definition to add, or to replace under the same name.
        /// @return Its number for the rest of the session, or nothing for an invalid name, no limit or a full catalog.
        std::optional<std::uint32_t> Add(AmmoType type);

        /// @param name Qualified name.
        /// @return The number given to it, or nothing.
        std::optional<std::uint32_t> Find(std::string_view name) const noexcept;

        /// @param kind Number of an added kind.
        /// @return Its definition, or null. Valid until the next Add.
        const AmmoType* Get(std::uint32_t kind) const noexcept;

        /// @return Number of added kinds.
        std::uint32_t GetSize() const noexcept
        {
            return static_cast<std::uint32_t>(types.size());
        }

    private:
        std::uint32_t first;         ///< Number of the first entry in types.
        std::uint32_t capacity;      ///< Most entries in types.
        std::vector<AmmoType> types; ///< Definitions in the order of their numbers.
    };
}
