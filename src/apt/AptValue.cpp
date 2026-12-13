#include <foundry/apt/AptValue.hpp>

#include <algorithm>
#include <cctype>
#include <charconv>

namespace foundry::apt
{
    /// Traversal limit for native member tables.
    namespace
    {
        /// Bounds the walks over a table in case the game's is broken.
        constexpr std::uint32_t MostItems = 1u << 16;
    }

    bool SameName(std::string_view left, std::string_view right) noexcept
    {
        return std::ranges::equal(left, right, [](char a, char b)
        {
            return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
        });
    }

    GPointer<Value> NativeHash::Find(std::string_view name) const noexcept
    {
        if (!Items || TotalSize > MostItems)
        {
            return nullptr;
        }
        for (std::uint32_t index = 0; index < TotalSize; ++index)
        {
            const HashItem& item = Items[index];
            if (!item.Key.IsEmpty() && SameName(item.Key.GetView(), name))
            {
                return item.Value;
            }
        }
        return nullptr;
    }

    std::string_view Text(GPointer<const Value> value) noexcept
    {
        return value && value->GetType() == ValueType::String ? value.As<const String>()->Text.GetView() : std::string_view();
    }

    std::optional<double> Number(GPointer<const Value> value) noexcept
    {
        if (!value)
        {
            return std::nullopt;
        }
        switch (value->GetType())
        {
        case ValueType::Float:
            return value.As<const Float>()->Number;
        case ValueType::Integer:
            return value.As<const Integer>()->Number;
        case ValueType::String: {
            const std::string_view digits = Text(value);
            std::int64_t result = 0;
            const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), result);
            if (digits.empty() || error != std::errc() || end != digits.data() + digits.size())
            {
                return std::nullopt;
            }
            return static_cast<double>(result);
        }
        default:
            return std::nullopt;
        }
    }
}
