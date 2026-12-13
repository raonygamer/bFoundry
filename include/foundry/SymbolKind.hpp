#pragma once

#include <cstdint>

namespace foundry
{
    /// What a symbol of the game is.
    enum class SymbolKind : std::uint8_t
    {
        /// Code, which may be hooked and called.
        Function,
        /// Anything else: a variable, a table, a constant.
        Data,
    };
}
