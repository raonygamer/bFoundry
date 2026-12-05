#include <blackout/apt/AptValue.hpp>

#include <algorithm>
#include <cctype>
#include <charconv>

namespace blackout::apt
{
    namespace
    {
        // Bounds the walks over a table in case the game's is broken.
        constexpr std::uint32_t MostItems = 1u << 16;
    }

    bool sameName(std::string_view left, std::string_view right) noexcept
    {
        return std::ranges::equal(left, right, [](char a, char b)
        {
            return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
        });
    }

    GPointer<Value> NativeHash::find(std::string_view name) const noexcept
    {
        if (!Items || TotalSize > MostItems)
        {
            return nullptr;
        }
        for (std::uint32_t index = 0; index < TotalSize; ++index)
        {
            const HashItem& item = Items[index];
            if (!item.Key.empty() && sameName(item.Key.view(), name))
            {
                return item.Value;
            }
        }
        return nullptr;
    }

    std::string_view text(GPointer<const Value> value) noexcept
    {
        return value && value->type() == ValueType::String ? value.as<const String>()->Text.view() : std::string_view();
    }

    std::optional<double> number(GPointer<const Value> value) noexcept
    {
        if (!value)
        {
            return std::nullopt;
        }
        switch (value->type())
        {
        case ValueType::Float:
            return value.as<const Float>()->Number;
        case ValueType::Integer:
            return value.as<const Integer>()->Number;
        case ValueType::String: {
            const std::string_view digits = text(value);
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
