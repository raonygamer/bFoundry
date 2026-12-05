#pragma once

#include <blackout/Export.hpp>

#include <blackout/GSymbol.hpp>

namespace bjit
{
    class Recompiler;
}

namespace blackout::game
{
    class CodeSearch;
}

namespace blackout::symbols
{
    // Names what the runtime knows of the game in table: each where the game's code shows it
    // is there, and left out, logged, where it differs.
    BLACKOUT_API void defineGameSymbols(const game::CodeSearch& code, GSymbolTable& table);

    // Binds the runtime's guest types to recompiler and table, names the game in table, and
    // returns it: for the runtime to make first, before anything that uses the names.
    BLACKOUT_API const GSymbolTable& nameGame(bjit::Recompiler& recompiler, GSymbolTable& table);
}
