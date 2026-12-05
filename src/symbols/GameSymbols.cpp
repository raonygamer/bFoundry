#include "symbols/GameSymbols.hpp"

#include "Log.hpp"
#include "game/CodeSearch.hpp"
#include "game/CodeSite.hpp"

#include <array>
#include <span>
#include <string_view>

namespace blackout::symbols
{
    namespace
    {
        struct GameSymbol
        {
            std::string_view Name;
            SymbolKind Kind;
            // Where it is in the USA release, and the code that shows it.
            game::CodeSite Site;
        };

        constexpr std::array<GameSymbol, 8> KnownSymbols{ {
            // The C runtime's heap, cdecl: malloc(size), realloc(block, size), free(block).
            { "CRT::malloc", SymbolKind::Function, { 0x000A1E2F, "FF 35 ? ? ? ? FF 74 24 08 E8 ? ? ? ? 59 59 C3" } },
            { "CRT::realloc", SymbolKind::Function, { 0x000A394A, "6A 10 68 ? ? ? ? E8 ? ? ? ? 33 FF 39 7D 08" } },
            { "CRT::free", SymbolKind::Function, { 0x000A3791, "6A 0C 68 ? ? ? ? E8 ? ? ? ? 33 F6 39 75 08" } },
            // Draws the front end's batched quads.
            { "FrontendBatch::flush", SymbolKind::Function, { 0x000D4C50, "F6 05 ? ? ? ? 10 75 15 56 57 B9 08 00 00 00" } },
            // Loads one of the front end's Flash movies, the movie in EAX.
            { "Movie::load", SymbolKind::Function, { 0x000D3620, "83 EC 10 53 56 8B F0 8B 47 48 48" } },
            // Makes the path of the film the player in ESI is to play.
            { "MoviePlayer::preparePath", SymbolKind::Function, { 0x001F3630, "57 8D 46 44 68 ? ? ? ? 50 E8" } },
            // Opens a film's file for its decoder.
            { "MovieStream::open", SymbolKind::Function, { 0x0023EC4D, "55 8B EC 83 EC 20 53 56 57" } },
            // The XDK's D3DDevice_SetTexture, left as the title's code by bRunner.
            { "D3DDevice::SetTexture", SymbolKind::Function, { 0x0026B370, "83 EC 08 53 8B 5C 24 10 55 8B 2D ? ? ? ? 57" } },
        } };
    }

    void defineGameSymbols(const game::CodeSearch& code, GSymbolTable& table)
    {
        for (const GameSymbol& symbol : KnownSymbols)
        {
            if (game::present(code, symbol.Name, std::span(&symbol.Site, 1)) && !table.define(symbol.Name, symbol.Site.Address, symbol.Kind))
            {
                logLine("runtime: {} is named twice", symbol.Name);
            }
        }
    }
}
