#include <blackout/black/Black.hpp>

#include <array>

// Each symbol's place in the USA release, the code that shows it is there in libhat's
// notation, and the evidence for its name and signature.
namespace black
{
    // The C runtime's heap: malloc(size), realloc(block, size), free(block).
    constinit GameFunction<GPointer<void>(std::uint32_t), Cdecl> Allocator::malloc = { "Allocator::malloc", { 0x000A1E2F, "FF 35 ? ? ? ? FF 74 24 08 E8 ? ? ? ? 59 59 C3" } };
    constinit GameFunction<GPointer<void>(GPointer<void>, std::uint32_t), Cdecl> Allocator::realloc = { "Allocator::realloc", { 0x000A394A, "6A 10 68 ? ? ? ? E8 ? ? ? ? 33 FF 39 7D 08" } };
    constinit GameFunction<void(GPointer<void>), Cdecl> Allocator::free = { "Allocator::free", { 0x000A3791, "6A 0C 68 ? ? ? ? E8 ? ? ? ? 33 F6 39 75 08" } };

    // Returns at once unless the front end's flags at +0x390F and +0x3913 are set; then
    // Draw2D::begin (0x121E7D), the films' surface (0x1217C0, the front end in EAX),
    // AptDisplay (0x121EC1), Batch2D::flush, Draw2D::end (0x121EDB) and
    // Draw2D::applyMaterial. Each state's render calls it, the front end from [0x2D199C]
    // (0x20B91B to 0x20BC0A, 0x20F883).
    constinit GameFunction<void(), Cdecl> FrontEnd::draw = { "FrontEnd::draw", { 0x00121E60, "8A 87 0F 39 00 00 84 C0 56 0F 84 ? ? ? ? 8A 87 13 39 00 00 84 C0 0F 84" } };
    // On the player at 0x2ED40C, while the byte at 0x2ED408 is 1.
    constinit GameFunction<void(), Cdecl> FrontEnd::rebuildText = { "FrontEnd::rebuildText", { 0x000ECA90, "A1 ? ? ? ? 85 C0 74 1C 8B 40 18 8B 08 56 8B 71 50" } };

    // Sets the 2D flags at 0x2F3694 and 0x2F3714; the front end's (0x121E7D) and the HUD's.
    constinit GameFunction<void(), Cdecl> Draw2D::begin = { "Draw2D::begin", { 0x000D99A0, "83 EC 20 B8 01 00 00 00 53 33 C9 56 A3 ? ? ? ? A2" } };
    constinit GameFunction<void(GPointer<const blackout::ui::Font>, GPointer<const char16_t>, float, float, float, GPointer<const std::array<float, 4>>), Stdcall> Draw2D::text = { "Draw2D::text", { 0x000D9600, "55 8B EC 81 EC 9C 00 00 00 8B 45 0C 0F B7 00" } };
    // The front end's from 0x121EDB.
    constinit GameFunction<void(), Cdecl> Draw2D::end = { "Draw2D::end", { 0x000D3740, "A1 ? ? ? ? 85 C0 8B 0D ? ? ? ? BA 01 00 00 00 75 18" } };
    // Binds each stage's texture from the material at 0x56EF30 where it differs from what it
    // last bound (0x2B29B8).
    constinit GameFunction<void(), Cdecl> Draw2D::applyMaterial = { "Draw2D::applyMaterial", { 0x00029EF0, "51 A1 ? ? ? ? 53 55 33 DB 3B C3 56 57" } };
    // The title's fade draws one over the whole screen.
    constinit GameFunction<void(GPointer<const float>), Cdecl> Draw2D::solidRectangle = { "Draw2D::solidRectangle", { 0x000D71A0, "55 8B EC 83 EC 18 8B 45 08 8B 08 F3 0F 10 40 08 F3 0F 58 00" } };

    // Where the material is about to change, and before Draw2D::end.
    constinit GameFunction<void(), Cdecl> Batch2D::flush = { "Batch2D::flush", { 0x000D4C50, "F6 05 ? ? ? ? 10 75 15 56 57 B9 08 00 00 00 BE" } };
    constinit GameFunction<void(GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>), Cdecl> Batch2D::solidRectangles = { "Batch2D::solidRectangles", { 0x000D6AA0, "55 8B EC 83 EC 24 53 56 57 8B F8 A1 ? ? ? ? BE 02 00 00 00" } };
    constinit GameFunction<void(GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>), Cdecl> Batch2D::texturedStrip = { "Batch2D::texturedStrip", { 0x000D6850, "55 8B EC 83 EC 20 53 8B 5D 10 56 57 8B F8 83 3D ? ? ? ? 02 0F 84 ? ? ? ? E8 ? ? ? ? BE 03 00 00 00" } };
    constinit GameFunction<void(GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>), Cdecl> Batch2D::texturedRectangles = { "Batch2D::texturedRectangles", { 0x000D6C00, "55 8B EC 83 EC 20 53 8B 5D 10 56 57 8B F8 83 3D ? ? ? ? 02 0F 84 ? ? ? ? E8 ? ? ? ? BE 01 00 00 00" } };

    // Ret 4; the player's from 0x13C02A; calls each item's draw at 0x2139D.
    constinit GameFunction<void(std::uint32_t), Stdcall> HUDList::draw = { "HUDList::draw", { 0x000DA4B0, "53 55 56 57 8B F9 8B F0 E8 ? ? ? ? BB 40 00 00 00 33 ED" } };

    // (placement, run): into the positions at 0x2EDB00 and the coordinates at 0x2EEAE0,
    // which the HUD keeps for the line's shadow and its face.
    constinit GameFunction<std::int32_t(std::uint32_t, std::uint32_t), Cdecl> Pickups::layOutLine = { "Pickups::layOutLine", { 0x0012C6F0, "55 8B EC 81 EC B4 00 00 00 8B 4D 0C 8B 51 04 53 56 33 F6 66 8B 32" } };

    // sub esp, 0x118; push ebp; mov ebp, [esp+0x120]; mov eax, [ebp+0x2C0].
    constinit GameFunction<void(std::uint32_t), Stdcall> SoundStreams::service = { "SoundStreams::service", { 0x00147900, "81 EC 18 01 00 00 55 8B AC 24 20 01 00 00 8B 85 C0 02 00 00" } };

    constinit GameSymbol Movie::load = { "Movie::load", { 0x000D3620, "83 EC 10 53 56 8B F0 8B 47 48 48" } };
    constinit GameSymbol MoviePlayer::preparePath = { "MoviePlayer::preparePath", { 0x001F3630, "57 8D 46 44 68 ? ? ? ? 50 E8" } };
    constinit GameSymbol MovieStream::open = { "MovieStream::open", { 0x0023EC4D, "55 8B EC 83 EC 20 53 56 57" } };

    constinit GameFunction<void(std::uint32_t, bjit::Address), Stdcall> D3DDevice::SetTexture = { "D3DDevice::SetTexture", { 0x0026B370, "83 EC 08 53 8B 5C 24 10 55 8B 2D ? ? ? ? 57" } };

    // Reads the world at World::Current; while its loader works, Sleep(16) or Sleep(6)
    // (0x1F9183, 0x1F9190), and otherwise Sleep(1) on every third call (0x1F9195 to the
    // ret 4).
    constinit GameFunction<void(std::uint32_t), Stdcall> World::waitForLoader = { "World::waitForLoader", { 0x001F9130, "8B 0D ? ? ? ? 85 C9 74 5B 83 B9" } };

    // push ecx; push ebx; push ebp; mov ebp, [esp+0x10]. Returns with ret 0x20.
    constinit GameFunction<void(GPointer<blackout::fixes::layout::WeaponInstance>, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t), Stdcall> WeaponInstance::updateFire = { "WeaponInstance::updateFire", { 0x001EEFD0, "51 53 55 8B 6C 24 10 8A D8 8B 85 F0" } };
    // sub esp, 8; push ebp; mov ebp, [esp+0x10]. Returns with ret 4.
    constinit GameFunction<void(GPointer<blackout::fixes::layout::AnimationController>), Stdcall> AnimationController::update = { "AnimationController::update", { 0x0017B130, "83 EC 08 55 8B 6C 24 10 33 C0 8B CD" } };

    // Thiscall, ret 4: the string with the ID in the language tables at +0xCE8, of which
    // there are 11; null while the table is not loaded (the byte at 0x2F3B0E).
    constinit GameFunction<GPointer<const char>(std::uint32_t), Stdcall> StringTable::lookup = { "StringTable::lookup", { 0x001F3A80, "A0 ? ? ? ? 84 C0 53 8B 5C 24 08 75 06 33 C0 5B C2 04 00 56 57 8B F1" } };

    // Ret 0x14; holds an empty EAStringC (inc word [0x2AC7EC]) and reads the interpreter's
    // mpCurrentFunction at +0x30.
    constinit GameFunction<bool(GPointer<blackout::apt::ActionInterpreter>, GPointer<blackout::apt::Value>, std::int32_t, std::int32_t, std::int32_t), Stdcall> AptActionInterpreter::setVariable = { "AptActionInterpreter::setVariable", { 0x00100DB0, "51 66 FF 05 ? ? ? ? 53 55 8B 6C 24 14 8B D8" } };
    // Thiscall, ret 0x18.
    constinit GameFunction<GPointer<blackout::apt::Value>(GPointer<blackout::apt::Value>, GPointer<blackout::apt::Value>, GPointer<const blackout::apt::EAString>, std::int32_t, std::int32_t, std::int32_t), Stdcall> AptActionInterpreter::getVariable = { "AptActionInterpreter::getVariable", { 0x000F8A90, "83 EC 0C 66 FF 05 ? ? ? ? 53 55 56 89 4C 24 10 8B 4C 24 24" } };
    // Takes a string from the free list at 0x2F4310, or allocates 0x10 bytes.
    constinit GameFunction<GPointer<blackout::apt::String>(GPointer<const char>), Cdecl> AptString::Create = { "AptString::Create", { 0x000F5600, "55 8B 6C 24 08 56 57 8B 3D ? ? ? ? 85 FF 0F 84" } };
    // Stdcall, ret 4: the pool's action queue at +0x80.
    constinit GameFunction<void(GPointer<blackout::apt::AnimationPool>), Stdcall> AptAnimationPoolData::runActions = { "AptAnimationPoolData::runActions", { 0x0010F180, "83 EC 08 8B 44 24 0C 53 56 8B B0 80 00 00 00 8B 5E 04 3B 5E 08" } };
    // Starts the bounds from the empty ones at 0x295D10 and 0x296004.
    constinit GameFunction<void(), Cdecl> AptCIH::measureBounds = { "AptCIH::measureBounds", { 0x000E9310, "F3 0F 10 05 ? ? ? ? F3 0F 10 0D ? ? ? ? 50 F3 0F 11 00" } };

    // Makes an AptString of each argument and pushes them on the interpreter's stack, then
    // strcpy's the result.
    constinit GameFunction<void(GPointer<const char>, GPointer<char>, std::int32_t), Cdecl> AptCallFunction = { "AptCallFunction", { 0x00101420, "81 EC 94 00 00 00 85 C0 53 56 57 74" } };
    // Which Castaway's Apt no longer has: pushes its arguments on the interpreter's stack as
    // they are, each AddRef'd (0x10130A).
    constinit GameFunction<void(GPointer<const char>, GPointer<char>, std::int32_t), Cdecl> AptCallFunctionWithValues = { "AptCallFunctionWithValues", { 0x00101260, "81 EC 88 00 00 00 85 C0 53 55 56 57 74 ? 50 8D 5C 24 14 E8" } };
    // Which Castaway's Apt no longer has: through setVariable (0x101881).
    constinit GameFunction<void(GPointer<const char>, GPointer<const char>), Cdecl> AptSetVariable = { "AptSetVariable", { 0x00101790, "51 53 56 8B 35 ? ? ? ? 33 DB 3B F3 57 0F 84" } };
    // Walks gpPool's levels.
    constinit GameFunction<GPointer<blackout::apt::CIH>(), Cdecl> AptGetAnimationAtLevel = { "_AptGetAnimationAtLevel", { 0x000F3E20, "57 8B F8 A1 ? ? ? ? 85 C0 0F 84" } };
    // The front end calls it each update at 0x124625.
    constinit GameFunction<void(std::uint32_t), Cdecl> AptAdvance = { "AptAdvance", { 0x00112520, "55 8B EC 83 E4 F8 81 EC 84 01 00 00 53 56 57 33 C0 B9 60 00 00 00" } };
    // Thiscall, ret 8; the front end calls it at 0x121EC1.
    constinit GameFunction<void(std::uint32_t, std::uint32_t), Stdcall> AptDisplay = { "AptDisplay", { 0x0010B400, "81 EC 84 00 00 00 8B 01 8B 08 A0 ? ? ? ? 55 56 33 F6" } };

    std::span<GameSymbol* const> symbols() noexcept
    {
        static constinit const std::array<GameSymbol*, 36> All = {
            &Allocator::malloc,
            &Allocator::realloc,
            &Allocator::free,
            &FrontEnd::draw,
            &FrontEnd::rebuildText,
            &Draw2D::begin,
            &Draw2D::text,
            &Draw2D::end,
            &Draw2D::applyMaterial,
            &Draw2D::solidRectangle,
            &Batch2D::flush,
            &Batch2D::solidRectangles,
            &Batch2D::texturedStrip,
            &Batch2D::texturedRectangles,
            &HUDList::draw,
            &Pickups::layOutLine,
            &SoundStreams::service,
            &Movie::load,
            &MoviePlayer::preparePath,
            &MovieStream::open,
            &D3DDevice::SetTexture,
            &World::waitForLoader,
            &WeaponInstance::updateFire,
            &AnimationController::update,
            &StringTable::lookup,
            &AptActionInterpreter::setVariable,
            &AptActionInterpreter::getVariable,
            &AptString::Create,
            &AptAnimationPoolData::runActions,
            &AptCIH::measureBounds,
            &AptCallFunction,
            &AptCallFunctionWithValues,
            &AptSetVariable,
            &AptGetAnimationAtLevel,
            &AptAdvance,
            &AptDisplay,
        };
        return All;
    }
}
