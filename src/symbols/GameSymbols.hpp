#pragma once

#include <blackout/GSymbol.hpp>

namespace blackout::game
{
    class CodeSearch;
}

namespace blackout::symbols
{
    // Names what the runtime knows of the game in table: each where the game's code shows it
    // is there, and left out, logged, where it differs.
    void defineGameSymbols(const game::CodeSearch& code, GSymbolTable& table);
}
