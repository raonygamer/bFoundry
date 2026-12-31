#include <foundry/arsenal/detail/AmmoCatalog.hpp>

#include <foundry/Identifier.hpp>

#include <algorithm>
#include <utility>

namespace foundry::arsenal
{
    std::optional<std::uint32_t> AmmoCatalog::Add(AmmoType type)
    {
        if (!Identifier(type.Name) || !type.Limit)
            return std::nullopt;
        if (const auto kind = Find(type.Name))
        {
            types[*kind - first] = std::move(type);
            return kind;
        }
        if (types.size() >= capacity)
            return std::nullopt;
        types.push_back(std::move(type));
        return first + GetSize() - 1;
    }

    std::optional<std::uint32_t> AmmoCatalog::Find(std::string_view name) const noexcept
    {
        const auto found = std::ranges::find(types, name, &AmmoType::Name);
        if (found == types.end())
            return std::nullopt;
        return first + static_cast<std::uint32_t>(found - types.begin());
    }

    const AmmoType* AmmoCatalog::Get(std::uint32_t kind) const noexcept
    {
        return kind >= first && kind - first < types.size() ? &types[kind - first] : nullptr;
    }
}
