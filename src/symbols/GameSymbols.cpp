#include "symbols/GameSymbols.hpp"

#include "game/CodeSearch.hpp"
#include "game/CodeSite.hpp"

#include <blackout/Logger.hpp>
#include <blackout/Title.hpp>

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

        constexpr std::array<GameSymbol, 20> KnownSymbols{ {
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
            // stdcall, one argument, called at the end of each frame. Reads the world at
            // World::Current; while its loader works, Sleep(16) or Sleep(6) (0x1F9183,
            // 0x1F9190), and otherwise Sleep(1) on every third call (0x1F9195 to the ret 4).
            { "World::waitForLoader", SymbolKind::Function, { 0x001F9130, "8B 0D ? ? ? ? 85 C9 74 5B 83 B9" } },
            // A weapon's fire update, stdcall with eight arguments, the weapon the first:
            // push ecx; push ebx; push ebp; mov ebp, [esp+0x10]. Returns with ret 0x20.
            { "WeaponInstance::updateFire", SymbolKind::Function, { 0x001EEFD0, "51 53 55 8B 6C 24 10 8A D8 8B 85 F0" } },
            // A player's animation update, stdcall with the controller as its one argument:
            // sub esp, 8; push ebp; mov ebp, [esp+0x10]. Returns with ret 4.
            { "AnimationController::update", SymbolKind::Function, { 0x0017B130, "83 EC 08 55 8B 6C 24 10 33 C0 8B CD" } },
            // EA's Apt, the front end's Flash player, by Apt's own names (see apt/AptValue.hpp).
            // bool AptActionInterpreter::setVariable(this, context, global,
            // lookInFunctionScope, member): stdcall, ret 0x14, the value in EAX and the
            // EAStringC name in EDX; holds an empty EAStringC (inc word [0x2AC7EC]) and reads
            // the interpreter's mpCurrentFunction at +0x30.
            { "AptActionInterpreter::setVariable", SymbolKind::Function, { 0x00100DB0, "51 66 FF 05 ? ? ? ? 53 55 8B 6C 24 14 8B D8" } },
            // AptValue* AptActionInterpreter::getVariable(context, with, name, global,
            // lookInFunctionScope, member): thiscall, ret 0x18.
            { "AptActionInterpreter::getVariable", SymbolKind::Function, { 0x000F8A90, "83 EC 0C 66 FF 05 ? ? ? ? 53 55 56 89 4C 24 10 8B 4C 24 24" } },
            // void AptCallFunction(method, result, count, ...): cdecl, the target's path in
            // EAX; makes an AptString of each argument and pushes them on the interpreter's
            // stack, then strcpy's the result into result where it is not null.
            { "AptCallFunction", SymbolKind::Function, { 0x00101420, "81 EC 94 00 00 00 85 C0 53 56 57 74" } },
            // AptString* AptString::Create(text): cdecl; takes a string from the free list at
            // 0x2F4310, or allocates 0x10 bytes.
            { "AptString::Create", SymbolKind::Function, { 0x000F5600, "55 8B 6C 24 08 56 57 8B 3D ? ? ? ? 85 FF 0F 84" } },
            // void (path, text), cdecl, which Castaway's Apt no longer has, so named for what it
            // does: makes an AptString of text and sets the variable at path from level 0
            // through setVariable (0x101881).
            { "AptSetVariable", SymbolKind::Function, { 0x00101790, "51 53 56 8B 35 ? ? ? ? 33 DB 3B F3 57 0F 84" } },
            // AptCIH* _AptGetAnimationAtLevel(), the level in EAX: walks gpPool's levels.
            { "_AptGetAnimationAtLevel", SymbolKind::Function, { 0x000F3E20, "57 8B F8 A1 ? ? ? ? 85 C0 0F 84" } },
            // void (path, method, result, count, ...), cdecl, which Castaway's Apt no longer
            // has, so named for what it does: AptCallFunction with AptValue* arguments, which
            // it pushes on the interpreter's stack as they are, each AddRef'd (0x10130A).
            // The target's path in EAX.
            { "AptCallFunctionWithValues", SymbolKind::Function, { 0x00101260, "81 EC 88 00 00 00 85 C0 53 55 56 57 74 ? 50 8D 5C 24 14 E8" } },
            // void AptAnimationPoolData::runActions(), with the pool as its one argument,
            // stdcall, ret 4: runs the actions queued in the pool's action queue at +0x80.
            { "AptAnimationPoolData::runActions", SymbolKind::Function, { 0x0010F180, "83 EC 08 8B 44 24 0C 53 56 8B B0 80 00 00 00 8B 5E 04 3B 5E 08" } },
            // The game's string table: const char* lookup(id), thiscall, ret 4, the table in
            // ECX: the string with the ID in the language tables at +0xCE8, of which there are
            // 11, or null; null while the table is not loaded (the byte at 0x2F3B0E).
            { "StringTable::lookup", SymbolKind::Function, { 0x001F3A80, "A0 ? ? ? ? 84 C0 53 8B 5C 24 08 75 06 33 C0 5B C2 04 00 56 57 8B F1" } },
        } };
    }

    void defineGameSymbols(const game::CodeSearch& code, GSymbolTable& table)
    {
        for (const GameSymbol& symbol : KnownSymbols)
        {
            if (game::present(code, symbol.Name, std::span(&symbol.Site, 1)) && !table.define(symbol.Name, symbol.Site.Address, symbol.Kind))
            {
                Logger::error("{} is named twice", symbol.Name);
            }
        }
    }

    const GSymbolTable& nameGame(bjit::Recompiler& recompiler, GSymbolTable& table)
    {
        detail::initialize(recompiler, table);
        defineGameSymbols(game::CodeSearch(recompiler), table);
        return table;
    }
}
