#pragma once

#include <bjit/Memory.hpp>

#include <cstdint>
#include <optional>
#include <string_view>

namespace blackout
{
    enum class SymbolKind : std::uint8_t
    {
        // Code, which may be hooked and called.
        Function,
        // Anything else: a variable, a table, a constant.
        Data,
    };

    struct Symbol
    {
        // In the release being run.
        bjit::Address Address;
        SymbolKind Kind;
    };

    // Names for what is in the game: its functions and data, by qualified names such as
    // "CRT::malloc" or "MoviePlayer::preparePath". The runtime names what it knows of the
    // game, where the game's code shows it is there; mods look them up, and name what they
    // find themselves for each other. A name stays until the mod that gave it stops.
    // Thread-safe.
    class SymbolTable
    {
    public:
        virtual ~SymbolTable() = default;

        // Names symbol, at its address in the release being run. False where the name is
        // taken or empty.
        virtual bool define(std::string_view name, Symbol symbol) = 0;

        // The symbol named name, if any.
        virtual std::optional<Symbol> find(std::string_view name) const = 0;

        // The function named name, if there is one.
        std::optional<bjit::Address> function(std::string_view name) const
        {
            const std::optional<Symbol> symbol = find(name);
            if (!symbol || symbol->Kind != SymbolKind::Function)
            {
                return std::nullopt;
            }
            return symbol->Address;
        }
    };
}
