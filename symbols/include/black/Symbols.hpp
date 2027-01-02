#pragma once

#include <cstdint>

/// BLACK USA locations. Map each address to the running release before checking its signature.
namespace black::symbols
{
    /// One title symbol. A question mark in a signature matches any byte.
    struct Symbol
    {
        const char* Name;      ///< Registry spelling, including the class where known.
        std::uint32_t Address; ///< Address in the USA executable or a kernel import.
        const char* Code;      ///< Expected bytes, empty where only the address is known.
        bool Function;         ///< Whether this denotes code.
    };

    /// Locations for EAString.
    struct EAString
    {
        /// EAStringC::s_EmptyInternalData.
        static constexpr Symbol EmptyInternalData = { "EAStringC::s_EmptyInternalData", 0x002AC7EC, "", false };
    };

    /// Locations for ActionInterpreter.
    struct ActionInterpreter
    {
        /// @note Ret 0x14; holds an empty EAStringC (inc word [0x2AC7EC]) and reads the interpreter's
        ///       mpCurrentFunction at +0x30.
        static constexpr Symbol SetVariable = { "AptActionInterpreter::setVariable", 0x00100DB0, "51 66 FF 05 ? ? ? ? 53 55 8B 6C 24 14 8B D8", true };
        /// @note Thiscall, ret 0x18.
        static constexpr Symbol GetVariable = { "AptActionInterpreter::getVariable", 0x000F8A90, "83 EC 0C 66 FF 05 ? ? ? ? 53 55 56 89 4C 24 10 8B 4C 24 24", true };
    };

    /// Locations for String.
    struct String
    {
        /// @note Takes a string from the free list at 0x2F4310, or allocates 0x10 bytes.
        static constexpr Symbol Create = { "AptString::Create", 0x000F5600, "55 8B 6C 24 08 56 57 8B 3D ? ? ? ? 85 FF 0F 84", true };
    };

    /// Locations for AnimationPool.
    struct AnimationPool
    {
        /// @note Stdcall, ret 4: the pool's action queue at +0x80.
        static constexpr Symbol RunActions = { "AptAnimationPoolData::runActions", 0x0010F180, "83 EC 08 8B 44 24 0C 53 56 8B B0 80 00 00 00 8B 5E 04 3B 5E 08", true };
    };

    /// Locations for CIH.
    struct CIH
    {
        /// @note Starts the bounds from the empty ones at 0x295D10 and 0x296004.
        static constexpr Symbol MeasureBounds = { "AptCIH::measureBounds", 0x000E9310, "F3 0F 10 05 ? ? ? ? F3 0F 10 0D ? ? ? ? 50 F3 0F 11 00", true };
    };

    /// Locations for PadSampler.
    struct PadSampler
    {
        /// @note Read as the game by its loop (0x20F6E5) and its clock's users (0x17B314, 0x206180).
        static constexpr Symbol Current = { "PadSampler::current", 0x002D45E8, "", false };
    };

    /// Locations for Game.
    struct Game
    {
        /// Game::current.
        static constexpr Symbol Current = { "Game::current", 0x002D45F0, "", false };
        /// Game::fontNamed.
        static constexpr Symbol FontNamed = { "Game::fontNamed", 0x00013CD0, "53 55 8B 6C 24 0C 56 8D 9D 7C 10 02 00 57 33 F6", true };
        /// Game::resumeStreaming.
        static constexpr Symbol ResumeStreaming = { "Game::resumeStreaming", 0x001BE8F0, "A1 ? ? ? ? 8A 88 C9 10 02 00 84 C9 74 0A C7 80 8C 10 02 00 02 00 00 00 C3", true };
    };

    /// Locations for MissionEnding.
    struct MissionEnding
    {
        /// @note Thiscall, in the state's table at 0x29528C; reads the game's clock at +0x20140 against End.
        static constexpr Symbol Update = { "MissionEnding::update", 0x0020DF20, "83 EC 10 57 8B 3D ? ? ? ? F3 0F 10 87 40 01 02 00 0F 2F 41 08", true };
    };

    /// Locations for World.
    struct World
    {
        /// @note ESI world, ECX unit. Returns AL and requests transition 2 at 0x1C7660.
        static constexpr Symbol ActivateNext = { "World::activateNext", 0x001C7620, "39 8E F0 5A 00 00 74 03 32 C0 C3 8D 51 01 33 C0", true };
        /// @note ECX world, ret 4. Requests transition 1 at 0x1B73CD.
        static constexpr Symbol Advance = { "World::advance", 0x001B73B0, "8B 91 F4 5A 00 00 0F B6 52 11 8B 81 F0 5A 00 00", true };
        /// @note 0x1EB23B unlinks each sector via the intrusive world list. 0x1EDCAB waits for unload.
        static constexpr Symbol Unlink = { "World::unlink", 0x001BEB40, "8B 87 B4 5C 00 00 53 33 DB 33 C9 3B C3 56 74 2E 3B C2", true };
        /// World::unload.
        static constexpr Symbol Unload = { "World::unload", 0x001EBD60, "53 55 8B 6C 24 0C 8B 85 E4 5A 00 00 83 C0 E3 83 F8 04 56 57", true };
        /// @note Read as the world by the loader's wait at 0x1F9130.
        static constexpr Symbol Current = { "World::current", 0x002D45D4, "", false };
        /// @note Reads the world at World::Current; while its loader works, Sleep(16) or Sleep(6) (0x1F9183,
        ///       0x1F9190), and otherwise Sleep(1) on every third call (0x1F9195 to the ret 4).
        static constexpr Symbol Load = { "World::load", 0x001EDC90, "81 EC 38 02 00 00 53 55 8B AC 24 44 02 00 00", true };
        /// World::waitForLoader.
        static constexpr Symbol WaitForLoader = { "World::waitForLoader", 0x001F9130, "8B 0D ? ? ? ? 85 C9 74 5B 83 B9", true };
    };

    /// Locations for LevelMemory.
    struct LevelMemory
    {
        /// @note 0x1FBA2E–0x1FBA3C invalidate the owner's dictionary entries before resetting its arena.
        static constexpr Symbol Instance = { "LevelMemory::instance", 0x002D12E8, "", false };
        /// LevelMemory::reset.
        static constexpr Symbol Reset = { "LevelMemory::reset", 0x001F40A0, "55 8B 6C 24 0C 56 57 8B 3D ? ? ? ? BE 04 00 00 00", true };
    };

    /// Locations for Resources.
    struct Resources
    {
        /// Resources::forgetArena.
        static constexpr Symbol ForgetArena = { "Resources::forgetArena", 0x001F82D0, "53 55 8B 6C 24 0C 56 57 8B F0 55 8D BE 90 0C 00 00 BB 0B 00 00", true };
        /// @note At 0x1FBD54 BLACK searches the textures at +0xC64 by string. Returns a resource or zero.
        static constexpr Symbol FindTexture = { "Resources::findTexture", 0x001FBCE0, "51 A1 ? ? ? ? 8B 88 E4 0D 00 00 53 55 56 8B 34 CD ? ? ? ? 57 E8 ? ? ? ? 8B 7C 24 18 8B 1D ? ? ? ? 3B C6", true };
        /// @note Searches the eleven geometry dictionaries at +0xC90.
        static constexpr Symbol FindModel = { "Resources::findModel", 0x001F83E0, "51 A1 ? ? ? ? 8B 88 E4 0D 00 00 53 55 56 8B 34 CD ? ? ? ? 57 E8 ? ? ? ? 8B 6C 24 20 8B 5C 24 1C 3B C6 8B 74 24 18 0F 94 44 24 13 33 FF 81 C6 90 0C 00 00", true };
    };

    /// Locations for PhysicsGroup.
    struct PhysicsGroup
    {
        /// @note One group per bank at 0xE02ED. The corresponding 0xDC42C registers its single body.
        static constexpr Symbol Construct = { "PhysicsGroup::construct", 0x000DEC60, "55 8B EC 83 E4 F0 83 EC 78 33 C0 53 8B 5D 08 66 89 46 0E", true };
    };

    /// Locations for UnitGrass.
    struct UnitGrass
    {
        /// UnitGrass::draw.
        static constexpr Symbol Draw = { "UnitGrass::draw", 0x00177000, "55 56 8B F0 A1 ? ? ? ? 8B 88 68 D6 00 00 57", true };
        /// UnitGrass::collect.
        static constexpr Symbol Collect = { "UnitGrass::collect", 0x001764B0, "83 EC 0C A1 ? ? ? ? F3 0F 10 86 70 04 00 00", true };
    };

    /// Locations for GrassField.
    struct GrassField
    {
        /// GrassField::submit.
        static constexpr Symbol Submit = { "GrassField::submit", 0x00173910, "55 8B EC 83 E4 F0 83 EC 68 8B 83 38 04 00 00", true };
        /// GrassField::brightness.
        static constexpr Symbol Brightness = { "GrassField::brightness", 0x002A8144, "", false };
    };

    /// Locations for UnitSlot.
    struct UnitSlot
    {
        /// UnitSlot::constructProps.
        static constexpr Symbol ConstructProps = { "UnitSlot::constructProps", 0x001D3610, "83 EC 10 53 55 8B 6C 24 1C 56 8B 75 30 33 DB 3B F3 57 89 5D 18", true };
        /// @note USA 0x1EB6B1 takes a stack pointer to the slot, ret 4 at 0x1EB7CE.
        static constexpr Symbol Release = { "UnitSlot::release", 0x001EB6B0, "55 8B 6C 24 08 8B 45 00 83 F8 02 0F 8C", true };
        /// @note Called with the active unit's slot at 0x1F11BE and once a unit has loaded at 0x1EBC5C, ret 4 at 0x1EB6A5.
        static constexpr Symbol Activate = { "UnitSlot::activate", 0x001EB440, "55 8B 6C 24 08 83 7D 00 1C 0F 85 ? ? ? ? 8B 45 10", true };
        /// @note Called for both slots at 0x1EBB5D and 0x1EBB69, ret 4 at 0x1EB434.
        static constexpr Symbol Deactivate = { "UnitSlot::deactivate", 0x001EB1F0, "55 8B 6C 24 08 8A 45 38 84 C0 0F 84 ? ? ? ? A1", true };
        /// UnitSlot::resetScript.
        static constexpr Symbol ResetScript = { "UnitSlot::resetScript", 0x001B4EB0, "53 55 56 8B F0 8B 46 0C 57 33 DB 33 FF 3B C3 7E 13 8B 46 08", true };
    };

    /// Locations for UnitProp.
    struct UnitProp
    {
        /// @note 0x1EB509 supplies the physics system, prop and zero, with ECX = -1 and EAX = 8.
        static constexpr Symbol RegisterPhysics = { "UnitProp::registerPhysics", 0x000E0820, "55 8B EC 83 E4 F0 51 53 8B 5D 08 56 8B F1 83 FE FF 57", true };
        /// @note 0x1EB51F pushes the world. 0x1CE207 links EAX into its object list.
        static constexpr Symbol Attach = { "UnitProp::attach", 0x001CE1F0, "55 8B EC 83 E4 F0 83 EC 14 53 8B 5D 08 56 8B F0 8B 83", true };
        /// @note 0x1EB2AF and 0x1EB2EF unregister ESI from the world in EDI with the cleanup flag set.
        static constexpr Symbol Detach = { "UnitProp::detach", 0x001CE270, "8A 86 3B 01 00 00 84 C0 0F 84 A0 00 00 00 8B 15", true };
    };

    /// Locations for CompactProp.
    struct CompactProp
    {
        /// @note The unit's props are made with it from the counts at 0x1C73C0, plain ret at 0x1D0111.
        static constexpr Symbol Construct = { "CompactProp::construct", 0x001CFF50, "55 8B EC 83 E4 F0 83 EC 28 56 57 8B C3 E8 ? ? ? ? 33 FF 3B D7", true };
        /// @note Set by the element constructor at 0x16112.
        static constexpr Symbol Methods = { "CompactProp::methods", 0x0028ECA8, "", false };
        /// CompactProp::damage.
        static constexpr Symbol Damage = { "CompactProp::damage", 0x001E8C50, "83 EC 08 8B 86 A4 01 00 00 83 F8 FF 89 44 24 04", true };
        /// CompactProp::change.
        static constexpr Symbol Change = { "CompactProp::change", 0x001E3DB0, "53 55 56 8B F0 8B 86 A4 01 00 00 83 F8 FF 74 13", true };
    };

    /// Locations for CompoundProp.
    struct CompoundProp
    {
        /// @note Takes the physics system's bodies for the unit's bank, read at 0x1D1A6F.
        static constexpr Symbol Construct = { "CompoundProp::construct", 0x001D1770, "55 8B EC 83 E4 F0 83 EC 28 53 57 8B C6 E8 ? ? ? ? 89 96 14 01 00 00", true };
        /// @note Set by the element constructor at 0x16122.
        static constexpr Symbol Methods = { "CompoundProp::methods", 0x0028ED98, "", false };
        /// CompoundProp::damage.
        static constexpr Symbol Damage = { "CompoundProp::damage", 0x001E5070, "83 EC 14 53 8B 5C 24 1C 56 8B F0 8B 8E A0 01 00", true };
        /// CompoundProp::change.
        static constexpr Symbol Change = { "CompoundProp::change", 0x001E4B80, "8B 4C 24 04 53 55 56 57 8B F0 8B 86 A0 01 00 00", true };
    };

    /// Locations for ModelDictionary.
    struct ModelDictionary
    {
        /// @note ESI holds the dictionary, 0x14B77 calls the model fixup for each entry.
        static constexpr Symbol RelocateModels = { "ModelDictionary::relocateModels", 0x00014B50, "53 8B C6 E8 ? ? ? ? 8B 46 08 33 DB 85 C0 7E 28 55 57", true };
    };

    /// Locations for WorldHit.
    struct WorldHit
    {
        /// @note The character's ground probe calls it at 0x1DF6AA and tests AL.
        static constexpr Symbol Trace = { "WorldHit::trace", 0x001DAFF0, "55 8B EC 83 E4 F0 81 EC 84 00 00 00 0F 28 19 0F 28 10", true };
    };

    /// Locations for ModelBundle.
    struct ModelBundle
    {
        /// @note EAX carries the package base, both dictionary pointers are rebased at 0xB5F32.
        static constexpr Symbol Relocate = { "ModelBundle::relocate", 0x000B5F20, "53 56 57 8B F8 8B 0F 8B 57 04 03 CF 8B F1 03 D7", true };
    };

    /// Locations for LookController.
    struct LookController
    {
        /// @note USA 0x1E1290 receives the manager in EAX, ret 12 at 0x1E1364.
        static constexpr Symbol Message = { "LookController::message", 0x001D54C0, "83 7C 24 04 05 53 8B D9 0F 85 8F 00 00 00 8B 83", true };
        /// LookController::readInput.
        static constexpr Symbol ReadInput = { "LookController::readInput", 0x001EC450, "55 8B EC 83 E4 F0 83 EC 74 53 8B D9 8B 83 8C 00 00 00 56 8B B0 9C 02 00 00", true };
        /// LookController::enter.
        static constexpr Symbol Enter = { "LookController::enter", 0x001BD360, "8B 81 8C 00 00 00 83 B8 84 03 00 00 02 75 25 A1", true };
    };

    /// Locations for DeathController.
    struct DeathController
    {
        /// DeathController::update.
        static constexpr Symbol Update = { "DeathController::update", 0x001C6410, "A1 ? ? ? ? F3 0F 10 48 1C 83 EC 0C 56 8B F1 0F BE 86 C4 00", true };
    };

    /// Locations for GameState.
    struct GameState
    {
        /// GameState::fail.
        static constexpr Symbol Fail = { "GameState::fail", 0x001F45C0, "83 49 0C 01 C2 04 00 CC CC CC CC CC CC CC CC CC", true };
        /// GameState::complete.
        static constexpr Symbol Complete = { "GameState::complete", 0x001F45B0, "83 49 0C 02 C2 04 00 CC CC CC CC CC CC CC CC CC", true };
    };

    /// Locations for Mission.
    struct Mission
    {
        /// Mission::continue.
        static constexpr Symbol Continue = { "Mission::continue", 0x001240D0, "56 8B 35 ? ? ? ? 57 6A 00 8D BE E7 38 00 00 6A 00 68 ? ? ? ? 8B C7", true };
        /// Mission::quit.
        static constexpr Symbol Quit = { "Mission::quit", 0x00124850, "8B 0D ? ? ? ? 56 57 BA 01 00 00 00 E8 ? ? ? ? BE ? ? ? ? E8 ? ? ? ? 8B 35", true };
        /// Mission::quitFailed.
        static constexpr Symbol QuitFailed = { "Mission::quitFailed", 0x00124750, "8B 0D ? ? ? ? 56 57 BA 01 00 00 00 E8 ? ? ? ? 8B 35 ? ? ? ? 6A 00 8D BE E7 38 00 00", true };
        /// Mission::levels.
        static constexpr Symbol Levels = { "Mission::levels", 0x00288648, "", false };
        /// @note Sets the loader's state as the next (0x2D0D68), the level's film by the level (Game + 0x2042C,
        ///       0x20DE2E) and asks the front end for "FMVPlayer" (0x20DE7F).
        static constexpr Symbol StartNew = { "Mission::startNew", 0x0020DE00, "8B 0D ? ? ? ? 8D 81 78 0F 02 00 A3 ? ? ? ? 0F B6 81 0C 02 02 00", true };
        /// @note Destructs the front end's movie (0x1241A3), loads Empty (0x1241F2), enters the mission's state
        ///       (0x12421F) and sets stage 1 (0x12422B).
        static constexpr Symbol Restart = { "Mission::restart", 0x00124190, "53 56 8B 35 ? ? ? ? 57 33 DB 53 8D BE E7 38 00 00", true };
    };

    /// Locations for CasingList.
    struct CasingList
    {
        /// CasingList::draw.
        static constexpr Symbol Draw = { "CasingList::draw", 0x00173650, "55 8B EC 83 E4 F0 81 EC F4 00 00 00 8B 4D 08 53 33 C0 56 33 F6 81 C1 B0 37 00 00", true };
    };

    /// Locations for SceneEffects.
    struct SceneEffects
    {
        /// SceneEffects::draw.
        static constexpr Symbol Draw = { "SceneEffects::draw", 0x00178C80, "51 53 8B 5C 24 0C 56 57 8D 83 A0 3E 05 00 E8 ? ? ? ? 8D BB 20 D0 02 00", true };
        /// SceneEffects::current.
        static constexpr Symbol Current = { "SceneEffects::current", 0x002D1990, "", false };
        /// SceneEffects::neutral.
        static constexpr Symbol Neutral = { "SceneEffects::neutral", 0x002AD690, "", false };
    };

    /// Locations for CameraBlur.
    struct CameraBlur
    {
        /// CameraBlur::update.
        static constexpr Symbol Update = { "CameraBlur::update", 0x00168A30, "55 8B EC 83 E4 F0 81 EC 80 00 00 00 0F 28 06 8B 0D ? ? ? ?", true };
        /// CameraBlur::draw.
        static constexpr Symbol Draw = { "CameraBlur::draw", 0x00173C30, "55 8B EC 83 E4 F0 81 EC 44 02 00 00 53 56 57 8B F1 E8 ? ? ? ? F3 0F 10 05", true };
    };

    /// Locations for EffectQuad.
    struct EffectQuad
    {
        /// EffectQuad::initialize.
        static constexpr Symbol Initialize = { "EffectQuad::initialize", 0x00161D00, "55 8B EC 83 E4 F0 83 EC 20 0F 57 C9 F3 0F 10 15 ? ? ? ? F3 0F 10 05 ? ? ? ? F3 0F 11 4E 08", true };
        /// EffectQuad::reflectionName.
        static constexpr Symbol ReflectionName = { "EffectQuad::reflectionName", 0x0028FFE0, "", false };
        /// EffectQuad::illuminated.
        static constexpr Symbol Illuminated = { "EffectQuad::illuminated", 0x002F3C44, "", false };
        /// EffectQuad::draw.
        static constexpr Symbol Draw = { "EffectQuad::draw", 0x0016B1E0, "55 8B EC 83 E4 F0 81 EC 38 01 00 00 A1 ? ? ? ? 53 57 8B B8 90 D5 00 00", true };
    };

    /// Locations for UnitEffects.
    struct UnitEffects
    {
        /// @note The unit cleanup at 0x1EB368 stops the matching placement list's eight layers per effect.
        static constexpr Symbol Detach = { "UnitEffects::detach", 0x00163C70, "51 53 56 33 DB 57 32 C0 0F BE F0 39 14 F1 74 0B FE C0 3C 02 7C F2", true };
    };

    /// Locations for MissionScore.
    struct MissionScore
    {
        /// MissionScore::recordKill.
        static constexpr Symbol RecordKill = { "MissionScore::recordKill", 0x001FF640, "55 8B EC 83 E4 F0 83 EC 0C 8B 0D ? ? ? ? 8B 81 70 10 02 00 81 C1 A0 0F 02 00", true };
        /// MissionScore::current.
        static constexpr Symbol Current = { "MissionScore::current", 0x002D12CC, "", false };
    };

    /// Locations for WeaponDatabase.
    struct WeaponDatabase
    {
        /// WeaponDatabase::noiseWeapons.
        static constexpr Symbol NoiseWeapons = { "WeaponDatabase::noiseWeapons", 0x002D67F8, "", false };
        /// WeaponDatabase::noiseClasses.
        static constexpr Symbol NoiseClasses = { "WeaponDatabase::noiseClasses", 0x002D680C, "", false };
        /// @note The weapons' construction reads its table at [[0x2D12D0]] (0x1CA030).
        static constexpr Symbol Current = { "WeaponDatabase::current", 0x002D12D0, "", false };
        /// @note Compares the two words at +0 and +4 of each 0x20-byte definition; or al, 0xFF where none.
        static constexpr Symbol Find = { "WeaponDatabase::find", 0x00014090, "8B 11 53 55 56 0F", true };
        /// @note Looks for a zero in the pool's occupancy at [edi+8], instances at [edi+4], 0x110 apart.
        static constexpr Symbol Create = { "WeaponDatabase::create", 0x001CEE10, "8B 4F 08 8A 11 53 8B 5C 24 08", true };
    };

    /// Locations for Character.
    struct Character
    {
        /// Character::submit.
        static constexpr Symbol Submit = { "Character::submit", 0x001C6150, "55 8B EC 83 E4 F0 51 53 56 57 8B F9 8B 87 20 03", true };
        /// Character::strike.
        static constexpr Symbol Strike = { "Character::strike", 0x001DFA90, "55 8B EC 83 E4 F0 83 EC 24 53 56 57 8B F9 8B 87 9C", true };
        /// Character::queueBlast.
        static constexpr Symbol QueueBlast = { "Character::queueBlast", 0x001CD310, "8B 44 24 1C 8B 54 24 18 53 8B 5C 24 14 56 57 50 8B 44 24 24 52 8B 54 24 20 50 8D B1 E0 01", true };
        /// Character::blast.
        static constexpr Symbol Blast = { "Character::blast", 0x001DF830, "55 8B EC 83 E4 F0 83 EC 24 53 56 8B 75 1C 57 8B", true };
        /// Character::impact.
        static constexpr Symbol Impact = { "Character::impact", 0x001DFC30, "55 8B EC 83 E4 F0 83 EC 14 53 8B 5D 14 8B 83 B4", true };
        /// Character::playerImpact.
        static constexpr Symbol PlayerImpact = { "Character::playerImpact", 0x001ED700, "55 8B EC 83 E4 F0 83 EC 38 56 57 8B F9 8B 87 84 03 00 00 85 C0", true };
        /// Character::crush.
        static constexpr Symbol Crush = { "Character::crush", 0x001D6000, "F3 0F 10 05 ? ? ? ? 0F 2F 44 24 04 77 6F 8B 82 84 03 00 00 85 C0 75 65 8B 82 24 03 00 00", true };
        /// @note Reads the AI's brain at [esi+0x324] and its Kind at +0x90, then the aligned block in EBX.
        static constexpr Symbol Place = { "Character::place", 0x001CCCA0, "55 8B EC 83 E4 F0 83 EC 5C 57", true };
        /// @note Combines the hash with the model's suffix (0xC09F0), looks the model up (0x1F83E0) and, where it is
        ///       loaded, stores it at [[ebx+0x258]+0xC]; the game's swap calls it first (0x1E88E5), as the
        ///       character's construction does for one the AI runs (0x1DA8B2).
        static constexpr Symbol SetWeaponModel = { "Character::setWeaponModel", 0x001C5CD0, "8B 44 24 04 8B 4C 24 08 8B D0 81", true };
        /// @note mov al, [ecx+0x8E1]; cmp al, 3: the character's HealthPacks against HealthPackLimit.
        static constexpr Symbol TakeHealthPack = { "Character::takeHealthPack", 0x001EA6B0, "8A 81 E1 08 00 00 3C 03 56 75", true };
        /// @note sub esp, 8; the character in EAX, read as a health fraction (0x15BB0) before the mode at [esp+0x14].
        static constexpr Symbol UseHealthPack = { "Character::useHealthPack", 0x001EA730, "83 EC 08 56 57 8B F8 8B CF E8", true };
        /// @note Constructs the character (0x1E03D0), sets Type to Player, then makes two empty slots (0x1E67F3 to
        ///       0x1E6836).
        static constexpr Symbol SetUpPlayer = { "Character::setUpPlayer", 0x001E6770, "53 56 57 8B F0 6A 01 8B DE E8", true };
        /// @note Player initialization at 0x1E6850 passes the character in ESI after setting its diameter.
        static constexpr Symbol RefreshCollider = { "Character::refreshCollider", 0x001BE010, "55 8B EC 83 E4 F0 83 EC 1C 8B 86 B8 00 00 00 8B 48 58 83 39 05", true };
        /// @note Passed in EDX to the pool check at 0x1B264B.
        static constexpr Symbol SetPosition = { "Character::setPosition", 0x001CE660, "55 8B EC 83 E4 F0 83 EC 28 0F 28 00 56 8B F1 57", true };
        /// Character::takeDamage.
        static constexpr Symbol TakeDamage = { "Character::takeDamage", 0x001E74B0, "55 8B EC 83 E4 F0 83 EC 74 8B 55 14 0F 57 C0 53", true };
        /// Character::die.
        static constexpr Symbol Die = { "Character::die", 0x00205C60, "55 8B EC 83 E4 F0 83 EC 24 53 8B 5D 0C 56 8B F0", true };
        /// Character::deathManager.
        static constexpr Symbol DeathManager = { "Character::deathManager", 0x002D19B0, "", false };
    };

    /// Locations for ProjectilePool.
    struct ProjectilePool
    {
        /// ProjectilePool::current.
        static constexpr Symbol Current = { "ProjectilePool::current", 0x002D1998, "", false };
        /// ProjectilePool::fireGrenade.
        static constexpr Symbol FireGrenade = { "ProjectilePool::fireGrenade", 0x001DCE60, "55 8B EC 83 E4 F0 83 EC 18 53 8B 5D 10 56 32 C0", true };
        /// ProjectilePool::throwGrenade.
        static constexpr Symbol ThrowGrenade = { "ProjectilePool::throwGrenade", 0x001DD000, "55 8B EC 83 E4 F0 83 EC 18 53 8A 5D 14 56 32 C0", true };
        /// ProjectilePool::fireRocket.
        static constexpr Symbol FireRocket = { "ProjectilePool::fireRocket", 0x001E35F0, "32 C0 53 0F BE D0 8A 9C 0A 20 37 00 00 84 DB 74", true };
        /// ProjectilePool::detonateGrenade.
        static constexpr Symbol DetonateGrenade = { "ProjectilePool::detonateGrenade", 0x001E3680, "83 EC 08 53 55 8B 6C 24 14 56 8D 88 00 37 00 00", true };
        /// ProjectilePool::removeRocket.
        static constexpr Symbol RemoveRocket = { "ProjectilePool::removeRocket", 0x001E34C0, "83 EC 08 53 55 8B 6C 24 14 8D 88 20 37 00 00 8D 98 80", true };
    };

    /// Locations for Projectile.
    struct Projectile
    {
        /// Projectile::updateGrenade.
        static constexpr Symbol UpdateGrenade = { "Projectile::updateGrenade", 0x001E4A30, "55 8B EC 83 E4 F0 83 EC 1C 56 8B F1 8A 86 17 01 00 00 84 C0 75 09 8B 45", true };
        /// Projectile::updateRocket.
        static constexpr Symbol UpdateRocket = { "Projectile::updateRocket", 0x001E43F0, "F6 05 ? ? ? ? 01 53 56 57 8B F9 75 22 A1 ? ? ? ? 0F 57 C0", true };
        /// Projectile::launchRocket.
        static constexpr Symbol LaunchRocket = { "Projectile::launchRocket", 0x001DDA70, "55 8B EC 83 E4 F0 83 EC 7C 84 DB 57 8B F8 0F 28", true };
    };

    /// Locations for PropAction.
    struct PropAction
    {
        /// PropAction::methods.
        static constexpr Symbol Methods = { "PropAction::methods", 0x0028EF58, "", false };
        /// PropAction::trigger.
        static constexpr Symbol Trigger = { "PropAction::trigger", 0x001B4CC0, "56 57 8B F9 8B 47 20 8A 48 04 33 F6 84 C9 76 1C 8B 4F 24 0F BE 40 08 8B 0C B1 8B 11 50 FF 52 5C", true };
    };

    /// Locations for AreaTrigger.
    struct AreaTrigger
    {
        /// AreaTrigger::methods.
        static constexpr Symbol Methods = { "AreaTrigger::methods", 0x0028EF88, "", false };
        /// AreaTrigger::unit.
        static constexpr Symbol Unit = { "AreaTrigger::unit", 0x001C1260, "8B 48 0C 8B 50 08 83 EC 14 57 51 52 8D 7C 24 10 E8 ? ? ? ? 8A 4C 24 1B 83 C4 08 80 F9 20", true };
        /// AreaTrigger::crosses.
        static constexpr Symbol Crosses = { "AreaTrigger::crosses", 0x001C9270, "55 8B EC 83 E4 F0 83 EC 68 8B 0D ? ? ? ? 0F 28 0B 0F 28 81 C0 01 00 00", true };
        /// AreaTrigger::test.
        static constexpr Symbol Test = { "AreaTrigger::test", 0x001C9370, "53 8B 5C 24 08 56 8B F1 8B C6 E8 F1 FE FF FF 84 C0", true };
    };

    /// Locations for SceneAction.
    struct SceneAction
    {
        /// SceneAction::type31.
        static constexpr Symbol Type31 = { "SceneAction::type31", 0x0028F0E0, "", false };
        /// SceneAction::type32.
        static constexpr Symbol Type32 = { "SceneAction::type32", 0x0028F0A4, "", false };
    };

    /// Locations for WeaponRig.
    struct WeaponRig
    {
        /// WeaponRig::selectDetail.
        static constexpr Symbol SelectDetail = { "WeaponRig::selectDetail", 0x0017DA70, "6A 01 E8 ? ? ? ? 8A 86 B6 00 00 00 33 C9 83 C4 04 3A C1", true };
        /// WeaponRig::updateAttachments.
        static constexpr Symbol UpdateAttachments = { "WeaponRig::updateAttachments", 0x0017F0A0, "55 8B EC 83 E4 F0 81 EC 74 01 00 00 53 8B 5D 08 56 57 83 C3 30", true };
        /// WeaponRig::request.
        static constexpr Symbol Request = { "WeaponRig::request", 0x0017F270, "83 EC 10 56 8B F1 8B 4E 54 C6 44 24 04 00 8B 51", true };
    };

    /// Locations for AIManager.
    struct AIManager
    {
        /// AIManager::reportShot.
        static constexpr Symbol ReportShot = { "AIManager::reportShot", 0x001A22B0, "55 8B EC 83 E4 F0 83 EC 08 83 F8 0B 53 56 74 6C", true };
        /// @note Read by the brains' updates; their brains from +0x2B00, 0x1FE0 apart.
        static constexpr Symbol Current = { "AIManager::current", 0x002D1988, "", false };
    };

    /// Locations for Glass.
    struct Glass
    {
        /// Glass::draw.
        static constexpr Symbol Draw = { "Glass::draw", 0x0016FD60, "56 57 8B F8 E8 ? ? ? ? 32 C0 E8 ? ? ? ? 8D B7 04 16 01 00 6A 00 8B C6", true };
    };

    /// Locations for LightVolume.
    struct LightVolume
    {
        /// LightVolume::draw.
        static constexpr Symbol Draw = { "LightVolume::draw", 0x00178C20, "56 8B C7 E8 ? ? ? ? 8B 35 ? ? ? ? 81 C6 B4 CA 00 00 E8 ? ? ? ? E8", true };
    };

    /// Locations for Tracers.
    struct Tracers
    {
        /// Tracers::initialize.
        static constexpr Symbol Initialize = { "Tracers::initialize", 0x00165890, "F6 05 ? ? ? ? 01 75 40 F3 0F 10 05 ? ? ? ? A1 ? ? ? ? F3 0F 11 05", true };
        /// Tracers::primary.
        static constexpr Symbol Primary = { "Tracers::primary", 0x00290008, "", false };
        /// Tracers::secondary.
        static constexpr Symbol Secondary = { "Tracers::secondary", 0x0028FFFC, "", false };
        /// Tracers::laser.
        static constexpr Symbol Laser = { "Tracers::laser", 0x0028FFF0, "", false };
        /// Tracers::build.
        static constexpr Symbol Build = { "Tracers::build", 0x00165450, "55 8B EC 83 E4 F0 83 EC 68 53 8B 5D 08 56 8B F0 A1 ? ? ? ? A8 01 75 38", true };
        /// Tracers::advance.
        static constexpr Symbol Advance = { "Tracers::advance", 0x00159AA0, "8A 15 ? ? ? ? 0F 57 C0 B9 01 00 00 00 84 D1 56 75 26 8B 15", true };
        /// Tracers::draw.
        static constexpr Symbol Draw = { "Tracers::draw", 0x0016AF90, "A1 ? ? ? ? 8B 88 90 D5 00 00 57 51 E8 ? ? ? ? A1 ? ? ? ? 33 FF 83 C4 04 3B C7", true };
        /// Tracers::add.
        static constexpr Symbol Add = { "Tracers::add", 0x00168E20, "55 8B EC 83 E4 F0 83 EC 08 84 DB 56 57 0F 85 96", true };
    };

    /// Locations for FireEffects.
    struct FireEffects
    {
        /// FireEffects::emit.
        static constexpr Symbol Emit = { "FireEffects::emit", 0x00169960, "55 8B EC 83 E4 F0 83 EC 78 8B 4D 0C 8B 55 08 8B", true };
    };

    /// Locations for WeaponSound.
    struct WeaponSound
    {
        /// WeaponSound::bind.
        static constexpr Symbol Bind = { "WeaponSound::bind", 0x001457C0, "8B 4C 24 10 8B 54 24 0C 55 8B 6C 24 08 57 50 8B", true };
        /// @note Copies the position into the sound with movaps once it has a definition (0x13FC23 to 0x13FC33).
        static constexpr Symbol Fire = { "WeaponSound::fire", 0x0013FC20, "55 8B EC 8B 48 58 83 E4 F0 85 C9 74 ? 8B 4D 08 0F 28 01 0F 29 40 10", true };
        /// @note Switches on the phase: below Started nothing, through Looping the loop's end, then the tail.
        static constexpr Symbol Update = { "WeaponSound::update", 0x0013FC90, "8B 48 5C 83 F9 03 0F 8C ? ? ? ? 83 F9 04 7E ?", true };
    };

    /// Locations for AIBrain.
    struct AIBrain
    {
        /// AIBrain::construct.
        static constexpr Symbol Construct = { "AIBrain::construct", 0x000145A0, "56 8B F1 C7 06 ? ? ? ? C7 86 D0 02 00 00 ? ? ? ? C7 86 A0 03 00 00", true };
        /// AIBrain::initialize.
        static constexpr Symbol Initialize = { "AIBrain::initialize", 0x001C4550, "53 55 8B 6C 24 0C 56 57 8D B5 D0 0E 00 00 8B C5", true };
        /// AIBrain::animate.
        static constexpr Symbol Animate = { "AIBrain::animate", 0x0017E280, "8A 86 34 02 00 00 83 EC 10 84 C0 0F 84 81 01 00", true };
        /// AIBrain::perceive.
        static constexpr Symbol Perceive = { "AIBrain::perceive", 0x001AD440, "55 8B EC 83 E4 F0 83 EC 64 53 56 57 8B 7D 08 8B", true };
        /// @note mov esi, ecx; sets Remove at +0x1FD0.
        static constexpr Symbol Think = { "AIBrain::think", 0x001E5F70, "56 8B F1 8B C6 E8 ? ? ? ? 8B 86", true };
        /// @note Ret 0xC.
        static constexpr Symbol Remember = { "AIBrain::remember", 0x001A7930, "55 8B EC 83 E4 F0 83 EC 74 F3 0F 10 05 ? ? ? ? 53", true };
    };

    /// Locations for Objective.
    struct Objective
    {
        /// Objective::advance.
        static constexpr Symbol Advance = { "Objective::advance", 0x001BA430, "83 EC 10 57 8B F8 8B 46 08 85 C0 0F 84 3A 01 00", true };
    };

    /// Locations for ObjectiveAction.
    struct ObjectiveAction
    {
        /// ObjectiveAction::trigger.
        static constexpr Symbol Trigger = { "ObjectiveAction::trigger", 0x001C2290, "8B 41 20 0F BE 50 0C 83 EA 00 74 24 4A 75 3D 8B", true };
    };

    /// Locations for Inventory.
    struct Inventory
    {
        /// @note USA indexed by the reserve number at 0x1B56C9.
        static constexpr Symbol Limits = { "Inventory::limits", 0x00288D04, "", false };
        /// @note USA ECX carries the inventory, EAX the reserve, ret 4 at 0x1B56E0.
        static constexpr Symbol AddAmmo = { "Inventory::addAmmo", 0x001B56C0, "66 8B 54 24 04 66 01 14 41 66 8B 14 45 ? ? ? ? 56 66 8B 34 41", true };
        /// @note mov ax, [esi+edx*2]; movzx cx, cl; cmp ax, cx. USA ret at 0x1B57B8.
        static constexpr Symbol TakeAmmo = { "Inventory::takeAmmo", 0x001B57A0, "66 8B 04 56 66 0F B6 C9 66 3B C1 73 03 32 C0 C3 2B C1 66 89 04 56", true };
        /// @note Ten words from the table at 0x288CF0, then a byte for each weapon at [ecx+0x14]. USA ret at 0x1B5837.
        static constexpr Symbol ResetAmmo = { "Inventory::resetAmmo", 0x001B57F0, "56 BA ? ? ? ? 8B C1 2B D1 BE 0A 00 00 00 57 66 8B 3C 02 66 89 38", true };
        /// @note USA EDI carries the inventory, ret 4 at 0x1C9EF9.
        static constexpr Symbol BeginTake = { "Inventory::beginTake", 0x001C9DD0, "8B 0D ? ? ? ? 8B 81 48 58 00 00 85 C0 53 74 34 0F B6 80 48 01 00 00", true };
        /// @note Stores the count at [esi+0x42] and the allocation of four bytes a slot at [esi+0x20], each cleared.
        static constexpr Symbol SetSlots = { "Inventory::setSlots", 0x001C2650, "57 0F BE F8 88 46 42 C1 E7 02 B8", true };
        /// @note Reads Busy at [eax+0x45], then the first two entries of [eax+0x20].
        static constexpr Symbol CanTake = { "Inventory::canTake", 0x001B5410, "8A 48 45 84 C9 53 75 2A 8B 40 20", true };
        /// @note and esp, -16; sub esp, 0xA4; the inventory's update calls it at 0x1F07C2.
        static constexpr Symbol Take = { "Inventory::take", 0x001E2920, "55 8B EC 83 E4 F0 81 EC A4 00 00 00 53 56 8B F0", true };
    };

    /// Locations for Pickup.
    struct Pickup
    {
        /// Pickup::update.
        static constexpr Symbol Update = { "Pickup::update", 0x001E4580, "55 8B EC 83 E4 F0 83 EC 08 8B 45 08 56 57 50 8B", true };
        /// Pickup::refresh.
        static constexpr Symbol Refresh = { "Pickup::refresh", 0x001CE1A0, "55 8B EC 83 E4 F0 83 EC 28 56 8B F0 0F 28 46 60 57 8D 44 24 10 50", true };
    };

    /// Locations for PickupManager.
    struct PickupManager
    {
        /// PickupManager::remove.
        static constexpr Symbol Remove = { "PickupManager::remove", 0x001BED90, "F6 86 52 01 00 00 08 74 0B A1 ? ? ? ? 8B 48 0C 51 EB 41", true };
        /// @note USA EAX is the manager, ret 0x14 at 0x1E1095.
        static constexpr Symbol DropWeapon = { "PickupManager::dropWeapon", 0x001E0EB0, "55 8B EC 83 E4 F0 83 EC 14 53 8A 5D 08 56 57 8B F8", true };
        /// PickupManager::drop.
        static constexpr Symbol Drop = { "PickupManager::drop", 0x001E10D0, "83 EC 08 53 55 56 57 8B 3D ? ? ? ? 8B F0 B8 02 00 00 00 8B CF C7 44 24 14 00 00 00 00 E8 ? ? ? ?", true };
        /// PickupManager::spawn.
        static constexpr Symbol Spawn = { "PickupManager::spawn", 0x001E1290, "55 56 57 8B F0 33 ED E8 ? ? ? ? 8B F8 85 FF", true };
        /// @note Gameplay pickup manager used by the mission object loader.
        static constexpr Symbol Current = { "PickupManager::current", 0x002D0D64, "", false };
        /// @note 0x1EE6A6 passes the manager in ECX. The return at 0x1B762C sets AL to one.
        static constexpr Symbol Reset = { "PickupManager::reset", 0x001B75D0, "53 33 DB 56 89 99 48 58 00 00 88 99 50 58 00 00 8D 91", true };
        /// @note 0x1EBBF3 passes the manager in EAX. Only linked pickups leave the spatial index.
        static constexpr Symbol Clear = { "PickupManager::clear", 0x001CE470, "53 55 56 8B F0 57 8D AE 04 58 00 00 BB 40 00 00 00 80", true };
        /// @note 0x20C43B passes the manager in EAX for virtual method +0x44 on all 64 objects.
        static constexpr Symbol Initialize = { "PickupManager::initialize", 0x001B7630, "53 56 8B F0 57 C6 86 50 58 00 00 00 8D BE 04 58 00 00", true };
    };

    /// Locations for ProfileManager.
    struct ProfileManager
    {
        /// @note The title's frame loads it into EAX for the manager's update at 0x20F781, 0x20F7CF and 0x20F80E.
        static constexpr Symbol Current = { "ProfileManager::current", 0x002D19BC, "", false };
        /// @note EAX file, no stack arguments, plain ret at 0x1F2E4D.
        static constexpr Symbol Sign = { "ProfileManager::sign", 0x001F2E20, "56 57 6A 01 8B F8 E8 ? ? ? ? 8B F0 83 FE FF 74 19 68 EC 17 00 00", true };
        /// @note EAX file, no stack arguments, sete al then ret at 0x1F2E10.
        static constexpr Symbol Verify = { "ProfileManager::verify", 0x001F2DC0, "83 EC 14 56 57 6A 01 8B F8 E8 ? ? ? ? 8B F0 83 FE FF 74 17 68 EC 17 00 00", true };
    };

    /// Locations for ProcessHeap.
    struct ProcessHeap
    {
        /// @note Read by the CRT heap accessor at 0x26FE9.
        static constexpr Symbol Current = { "ProcessHeap::current", 0x00566154, "", false };
    };

    /// Locations for GameTimer.
    struct GameTimer
    {
        /// @note The clock's update at 0xBE3F0: cmp against [frame] at 0xBE3F3, movss xmm0, [RetailStep] at 0xBE45B.
        static constexpr Symbol Frame = { "GameTimer::frame", 0x002F4368, "", false };
        /// GameTimer::retailStep.
        static constexpr Symbol RetailStep = { "GameTimer::retailStep", 0x002F3A38, "", false };
    };

    /// Locations for Random.
    struct Random
    {
        /// Random::particles.
        static constexpr Symbol Particles = { "Random::particles", 0x002D9530, "", false };
        /// Random::weapons.
        static constexpr Symbol Weapons = { "Random::weapons", 0x002D6840, "", false };
    };

    /// Locations for PhysicsAssembly.
    struct PhysicsAssembly
    {
        /// PhysicsAssembly::construct.
        static constexpr Symbol Construct = { "PhysicsAssembly::construct", 0x0007BC40, "83 EC 08 8B 4C 24 10 8B 44 24 0C 51 8D 54", true };
        /// PhysicsAssembly::wake.
        static constexpr Symbol Wake = { "PhysicsAssembly::wake", 0x0007BF20, "55 57 8B F9 8B 47 08 33 ED 85 C0 76 3E 53", true };
    };

    /// Locations for PhysicsWorld.
    struct PhysicsWorld
    {
        /// @note 0x75657 passes the world in ECX. The walker calls 0x785F0 for active links from the sentinel at +0x340.
        static constexpr Symbol PrepareJoints = { "PhysicsWorld::prepareJoints", 0x00077560, "57 8B F9 8B 4F 50 33 C0 3B C8 89 47 3C 89 47 38 74 44 53 8B 5F 10 55 8D AF 40 03 00 00", true };
        /// @note 0x75650 passes the world in ECX. The loop visits +0x30 contacts at +0x0C in 0x100-byte steps.
        static constexpr Symbol PrepareContacts = { "PhysicsWorld::prepareContacts", 0x000775C0, "53 56 57 8B F9 8B 47 30 8B 5F 0C 33 F6 85 C0 76 15 8B CB E8 08 3A 00 00 8B 47 30 46 81 C3 00 01 00 00", true };
        /// @note 0x75698 passes the world in ECX. Its list walker calls 0x77910 once per body until +0x270.
        static constexpr Symbol Integrate = { "PhysicsWorld::integrate", 0x00076860, "56 8B B1 9C 02 00 00 57 8D B9 70 02 00 00 8B FF 8B CE E8 99 10 00 00 8B 76 2C 3B F7 75 F2 5F 5E C3", true };
        /// @note The dispatcher at 0x7565C passes the world in ECX to one of three loops, all returning at 0x75696.
        static constexpr Symbol SolveContacts = { "PhysicsWorld::solveContacts", 0x00076890, "55 8B EC 83 EC 14 8B 41 0C 8B 51 08 89 45 EC 8B 41 30 8B 89 98 03 00 00", true };
        /// PhysicsWorld::solveJoints.
        static constexpr Symbol SolveJoints = { "PhysicsWorld::solveJoints", 0x00076BD0, "55 8B EC 83 EC 14 8B 41 10 8B 51 08 89 45 EC 8B 41 38 8B 89 98 03 00 00", true };
        /// PhysicsWorld::solveCombined.
        static constexpr Symbol SolveCombined = { "PhysicsWorld::solveCombined", 0x00076F20, "55 8B EC 83 EC 1C 8B 41 0C 8B 51 10 89 45 E4 8B 41 08 89 55 F0 8B 51 30 89 45 EC 8B 41 38 8B 89 98 03 00 00", true };
    };

    /// Locations for PhysicsLimits.
    struct PhysicsLimits
    {
        /// @note 0xDF6F7–0xDF857 measure, initialize and link both allocations in order. All four
        ///       queries and constructors take an output pointer followed by the limits and return the base.
        static constexpr Symbol Defaults = { "PhysicsLimits::defaults", 0x00562F40, "", false };
    };

    /// Locations for PhysicsSolver.
    struct PhysicsSolver
    {
        /// PhysicsSolver::measureSolver.
        static constexpr Symbol MeasureSolver = { "PhysicsSolver::measureSolver", 0x0007CFC0, "83 EC 30 8D 44 24 18 50 8B 44 24 3C E8 ? ? ? ? 8B 08", true };
        /// PhysicsSolver::measurePairs.
        static constexpr Symbol MeasurePairs = { "PhysicsSolver::measurePairs", 0x0007DB70, "83 EC 28 8B 44 24 30 57 8D 7C 24 18 E8 ? ? ? ? 8B 08", true };
        /// PhysicsSolver::construct.
        static constexpr Symbol Construct = { "PhysicsSolver::construct", 0x0007D010, "83 EC 38 53 55 56 57 8B 7C 24 50 8D 44 24 30 50 8B C7", true };
        /// PhysicsSolver::constructPairs.
        static constexpr Symbol ConstructPairs = { "PhysicsSolver::constructPairs", 0x0007DBC0, "83 EC 30 53 8B 5C 24 3C 55 56 57 8B C3 8D 7C 24 2C", true };
        /// PhysicsSolver::bindPairs.
        static constexpr Symbol BindPairs = { "PhysicsSolver::bindPairs", 0x0007C130, "83 EC 08 56 8B F1 8B 4E 1C 85 C9 57 8B 7C 24 14 89 7E 14", true };
        /// PhysicsSolver::attach.
        static constexpr Symbol Attach = { "PhysicsSolver::attach", 0x0007C530, "83 EC 1C 53 8B 5C 24 24 8B 43 08 55 56 8B", true };
        /// PhysicsSolver::detach.
        static constexpr Symbol Detach = { "PhysicsSolver::detach", 0x0007D580, "83 EC 08 8B 44 24 0C 53 55 56 57 8B 38 8B", true };
    };

    /// Locations for ShapeMethods.
    struct ShapeMethods
    {
        /// ShapeMethods::box.
        static constexpr Symbol Box = { "ShapeMethods::box", 0x0029811C, "", false };
    };

    /// Locations for PhysicsSystem.
    struct PhysicsSystem
    {
        /// @note 0xDD371 resets the 166 owners. Both removal paths clear the same owner and unlink the collider.
        static constexpr Symbol BodyOwners = { "PhysicsSystem::bodyOwners", 0x002ED418, "", false };
        /// PhysicsSystem::beginMission.
        static constexpr Symbol BeginMission = { "PhysicsSystem::beginMission", 0x000DD2E0, "55 8B EC 83 E4 F0 83 EC 0C A1 ? ? ? ? F3 0F 10 80 3C 01 02 00 8B 0E", true };
        /// PhysicsSystem::registerCharacter.
        static constexpr Symbol RegisterCharacter = { "PhysicsSystem::registerCharacter", 0x000DF400, "55 8B EC 83 E4 F0 83 EC 08 56 57 33 C0 8D 49 00 8A 8C 03 60 29 00 00", true };
        /// PhysicsSystem::findCollider.
        static constexpr Symbol FindCollider = { "PhysicsSystem::findCollider", 0x000DBA70, "56 8B F1 8B 08 E8 ? ? ? ? 2B 30 B8 E9 A2 8B 2E F7 EE", true };
        /// PhysicsSystem::removeProp.
        static constexpr Symbol RemoveProp = { "PhysicsSystem::removeProp", 0x000DBB60, "55 8B 6C 24 08 57 33 FF 8D 43 50 EB 03 8D 49 00", true };
        /// PhysicsSystem::removeCharacter.
        static constexpr Symbol RemoveCharacter = { "PhysicsSystem::removeCharacter", 0x000DBBE0, "55 8B 6C 24 08 57 33 FF 8D 83 20 23 00 00 8B FF", true };
        /// PhysicsSystem::current.
        static constexpr Symbol Current = { "PhysicsSystem::current", 0x002D45F4, "", false };
    };

    /// Locations for DecalList.
    struct DecalList
    {
        /// DecalList::initialize.
        static constexpr Symbol Initialize = { "DecalList::initialize", 0x00164850, "55 8B EC 83 E4 F0 83 EC 18 F3 0F 10 05 ? ? ? ? 56 F3 0F 11 44 24 0C", true };
        /// DecalList::textureName.
        static constexpr Symbol TextureName = { "DecalList::textureName", 0x0028FFD4, "", false };
        /// DecalList::atlas.
        static constexpr Symbol Atlas = { "DecalList::atlas", 0x002D80E0, "", false };
        /// DecalList::begin.
        static constexpr Symbol Begin = { "DecalList::begin", 0x0015AC90, "55 8B EC 83 E4 F8 83 EC 0C A1 ? ? ? ? 85 C0 F3 0F 10 05 ? ? ? ? 56", true };
        /// DecalList::world.
        static constexpr Symbol World = { "DecalList::world", 0x0016C510, "53 56 8B F7 BB 08 00 00 00 8D A4 24 00 00 00 00 8A 46 0D 84 C0 74 1C 66", true };
        /// DecalList::props.
        static constexpr Symbol Props = { "DecalList::props", 0x0016C4C0, "53 56 8D B7 88 00 00 00 BB 0C 00 00 00 8D 49 00 8A 46 05 84 C0", true };
        /// DecalList::parts.
        static constexpr Symbol Parts = { "DecalList::parts", 0x0016C440, "53 55 56 8D B7 48 01 00 00 BB 08 00 00 00 8B FF 8A 46 05 84 C0", true };
    };

    /// Locations for ShadowList.
    struct ShadowList
    {
        /// ShadowList::draw.
        static constexpr Symbol Draw = { "ShadowList::draw", 0x001700B0, "55 8B EC 83 E4 F0 81 EC 44 01 00 00 A1 ? ? ? ? 8B 88 90 D5 00 00 53 56 57 51", true };
        /// ShadowList::visit.
        static constexpr Symbol Visit = { "ShadowList::visit", 0x0016C5E0, "55 8B EC 83 E4 F0 81 EC E8 00 00 00 8B 45 08 F3 0F 10 05 ? ? ? ? 0F 2F 40 14", true };
        /// ShadowList::query.
        static constexpr Symbol Query = { "ShadowList::query", 0x000D2260, "55 8B EC 83 E4 F0 81 EC 54 02 00 00 53 8B 5D 08 56 8B 75 0C 57 8B C6 8B CB", true };
        /// ShadowList::textureName.
        static constexpr Symbol TextureName = { "ShadowList::textureName", 0x00290028, "", false };
    };

    /// Locations for Sky.
    struct Sky
    {
        /// Sky::initialize.
        static constexpr Symbol Initialize = { "Sky::initialize", 0x00173B80, "56 33 F6 68 C0 41 00 00 89 35 ? ? ? ? 89 35 ? ? ? ? 89 35", true };
        /// Sky::prepare.
        static constexpr Symbol Prepare = { "Sky::prepare", 0x001EC010, "55 8B EC 83 E4 F0 81 EC D8 01 00 00 F3 0F 10 05 ? ? ? ? F3 0F 11 44", true };
        /// Sky::draw.
        static constexpr Symbol Draw = { "Sky::draw", 0x001EB080, "55 8B EC 83 E4 F0 83 EC 1C F3 0F 10 50 04 F3 0F 10 18 F3 0F 10 05", true };
        /// Sky::gradient.
        static constexpr Symbol Gradient = { "Sky::gradient", 0x002D9EB4, "", false };
        /// Sky::clouds.
        static constexpr Symbol Clouds = { "Sky::clouds", 0x002D9EB8, "", false };
        /// Sky::overcast.
        static constexpr Symbol Overcast = { "Sky::overcast", 0x002D80DC, "", false };
        /// Sky::planar.
        static constexpr Symbol Planar = { "Sky::planar", 0x00565624, "", false };
    };

    /// Locations for ParticleQueues.
    struct ParticleQueues
    {
        /// ParticleQueues::draw.
        static constexpr Symbol Draw = { "ParticleQueues::draw", 0x00175B80, "55 8B EC 83 E4 F0 81 EC 74 01 00 00 A1 ? ? ? ? 53 56 57 50 8D 44 24 34", true };
        /// ParticleQueues::time.
        static constexpr Symbol Time = { "ParticleQueues::time", 0x002D80E4, "", false };
        /// ParticleQueues::current.
        static constexpr Symbol Current = { "ParticleQueues::current", 0x002D9540, "", false };
    };

    /// Locations for SparkSystem.
    struct SparkSystem
    {
        /// SparkSystem::draw.
        static constexpr Symbol Draw = { "SparkSystem::draw", 0x0016FC40, "56 6A 00 33 C9 E8 ? ? ? ? 33 F6 83 C4 04 66 39 B7 0C 60 00 00", true };
    };

    /// Locations for FogSettings.
    struct FogSettings
    {
        /// FogSettings::current.
        static constexpr Symbol Current = { "FogSettings::current", 0x002D19C0, "", false };
        /// FogSettings::apply.
        static constexpr Symbol Apply = { "FogSettings::apply", 0x0016FAB0, "55 8B EC 83 E4 F0 83 EC 1C F3 0F 10 43 10 D9 07", true };
    };

    /// Locations for ScreenTint.
    struct ScreenTint
    {
        /// ScreenTint::draw.
        static constexpr Symbol Draw = { "ScreenTint::draw", 0x0016FF20, "55 8B EC 83 E4 F0 83 EC 34 A1 ? ? ? ? 0F 28 40 50 53 8B 5D 08 56", true };
    };

    /// Locations for Display.
    struct Display
    {
        /// Display::beginFrame.
        static constexpr Symbol BeginFrame = { "Display::beginFrame", 0x001762B0, "55 8B EC 83 E4 F0 83 EC 24 53 56 57 8B F1 E8", true };
        /// Display::selectCamera.
        static constexpr Symbol SelectCamera = { "Display::selectCamera", 0x00170580, "F3 0F 10 05 ? ? ? ? F3 0F 10 0D ? ? ? ? F3 0F 58 C8", true };
        /// Display::lightingGain.
        static constexpr Symbol LightingGain = { "Display::lightingGain", 0x0055CB00, "", false };
        /// Display::current.
        static constexpr Symbol Current = { "Display::current", 0x002D67F4, "", false };
        /// Display::gammaRamp.
        static constexpr Symbol ActiveGammaRamp = { "Display::gammaRamp", 0x002D68D8, "", false };
        /// @note 0xEE0 into the device's state at 0x279B50.
        static constexpr Symbol ActiveViewport = { "Display::viewport", 0x0027AA30, "", false };
        /// Display::stageInset.
        static constexpr Symbol StageInset = { "Display::stageInset", 0x00295DA4, "", false };
    };

    /// Locations for PictureSetup.
    struct PictureSetup
    {
        /// @note SetGammaLevel, the picture setup's native, stores the level here, over 100 in the game's options and
        ///       in the display.
        static constexpr Symbol Brightness = { "PictureSetup::brightness", 0x002F417C, "", false };
    };

    /// Locations for Language.
    struct Language
    {
        /// Language::current.
        static constexpr Symbol Current = { "Language::current", 0x002D0D78, "", false };
        /// Language::speechSuffixes.
        static constexpr Symbol SpeechSuffixes = { "Language::speechSuffixes", 0x002AB3D4, "", false };
    };

    /// Locations for Input.
    struct Input
    {
        /// Input::map.
        static constexpr Symbol Map = { "Input::map", 0x002F3BD4, "", false };
    };

    /// Locations for FrontEnd.
    struct FrontEnd
    {
        /// @note Updated at 0x20F0DE; each state's render draws it from here (0x20B91B to 0x20BC0A).
        static constexpr Symbol Current = { "FrontEnd::current", 0x002D199C, "", false };
        /// @note USA 0x20EE23 selects N or P and 0x20EE38 looks up the second filename argument.
        static constexpr Symbol PALFilms = { "FrontEnd::palFilms", 0x002D198C, "", false };
        /// FrontEnd::filmLanguages.
        static constexpr Symbol FilmLanguages = { "FrontEnd::filmLanguages", 0x00288318, "", false };
        /// FrontEnd::films.
        static constexpr Symbol Films = { "FrontEnd::films", 0x0029D9C0, "", false };
        /// @note The text the front end's update compares the page with (0x12438A) and loads between pages
        ///       (0x1244A2).
        static constexpr Symbol EmptyMovie = { "FrontEnd::emptyMovie", 0x002932E0, "", false };
        /// @note Returns at once unless the front end's flags at +0x390F and +0x3913 are set; then Draw2D::begin
        ///       (0x121E7D), the films' surface (0x1217C0, the front end in EAX), AptDisplay (0x121EC1),
        ///       Batch2D::flush, Draw2D::end (0x121EDB) and Draw2D::ApplyMaterial. Each state's render calls it, the
        ///       front end from [0x2D199C] (0x20B91B to 0x20BC0A, 0x20F883).
        static constexpr Symbol Draw = { "FrontEnd::draw", 0x00121E60, "8A 87 0F 39 00 00 84 C0 56 0F 84 ? ? ? ? 8A 87 13 39 00 00 84 C0 0F 84", true };
        /// @note On the player at 0x2ED40C, while the byte at 0x2ED408 is 1.
        static constexpr Symbol RebuildText = { "FrontEnd::rebuildText", 0x000ECA90, "A1 ? ? ? ? 85 C0 74 1C 8B 40 18 8B 08 56 8B 71 50", true };
        /// @note sprintf("%d", number), then plays the sound named that (0x1489D0, 0x148BF0).
        static constexpr Symbol PlaySound = { "FrontEnd::playSound", 0x0011A610, "A1 ? ? ? ? 8B 54 24 04 8B 88 C8 D3 00 00", true };
        /// @note Looks for "f_scroll", "f_map" and "p_scroll" in the name (0x2AC288, 0x2AC28C, 0x2AC284) and keeps
        ///       the number where it finds one: f_scroll's at 0x2F4160, 0x2F4148 and 0x2F4174, f_map's at 0x2F4128,
        ///       p_scroll's at 0x2F4144.
        static constexpr Symbol SoundNames = { "FrontEnd::soundNames", 0x002AC284, "", false };
        /// FrontEnd::loadSound.
        static constexpr Symbol LoadSound = { "FrontEnd::loadSound", 0x00113DE0, "A1 ? ? ? ? 56 57 8B 7C 24 14 50 57 E8", true };
        /// @note Calls installAptFuncs (0x122037), then AptAllocatorInitialize (0x12205C) and AptInitialize
        ///       (0x1220F3).
        static constexpr Symbol StartApt = { "FrontEnd::startApt", 0x00121FC0, "55 8B EC 83 E4 F0 83 EC 48 A1 ? ? ? ? 0F", true };
        /// @note The four movie slots at +0x13A8, 0x8C4 apart, then AptShutdown (0x122265) and a jump to
        ///       AptAllocatorShutdown (0x12226F).
        static constexpr Symbol StopApt = { "FrontEnd::stopApt", 0x00122210, "56 57 8D B3 A8 13 00 00 BF 04 00 00 00", true };
        /// @note 77 calls, each after mov ecx, name and push function.
        static constexpr Symbol RegisterNative = { "FrontEnd::registerNative", 0x00112FC0, "53 8B 5C 24 08 8B C1", true };
        /// @note Sets Game + 0x20264 and clears the profile state (0x113550).
        static constexpr Symbol StartBootCheckProfile = { "FrontEnd::StartBootCheckProfile", 0x00113550, "A1 ? ? ? ? B9 01 00 00 00 89 88 ? ? ? ? A1", true };
        /// @note Compares the settings at Game + 0x2014C with a copy of the profile's (0x2D1984 + 0x20); where they
        ///       differ and the object at 0x2D19B4 allows it (+0x6A5 clear), sets Game + 0x20264 and starts the save
        ///       (0x2AC348 = 6); else calls 0x1F8B50 on FrontEndState (Game + 0x20220), which goes back (0x114E00).
        static constexpr Symbol StartAutosaveSettings = { "FrontEnd::StartAutosaveSettings", 0x00114E00, "55 8B EC 83 E4 F8 81 EC C0 00 00 00 A1 ? ? ? ? 8B 90 54 01 02 00", true };
        /// @note atoi of its first parameter; for 0, sets the front end's start listener (0x11A750).
        static constexpr Symbol ListenForPlayer = { "FrontEnd::ListenForPlayer", 0x0011A7F0, "8B 44 24 04 50 E8 ? ? ? ? 83 C4 04 85", true };
        /// @note Searches the 0x70 entries of 0x14 bytes at +0xC for the hash or a free one.
        static constexpr Symbol BindVariable = { "FrontEnd::bindVariable", 0x001146A0, "33 C0 8D 4F 0C 8B 11 3B D6 74 13 83 FA FF 74 0E 40 83 C1 14 83 F8 70 7C EC", true };
        /// @note pfnLoadAnimation calls it first; the widescreen "%s_wide" lookup at 0x122421.
        static constexpr Symbol FindMovie = { "FrontEnd::findMovie", 0x00114280, "83 EC 08 53 55 56 57 8B F0", true };
        /// @note From +0x3840 to +0x3860.
        static constexpr Symbol RememberPage = { "FrontEnd::rememberPage", 0x00112CA0, "8D ? ? ? ? 00 6A 20 51", true };
    };

    /// Locations for DrawPalette.
    struct DrawPalette
    {
        /// @note USA 0x26B53C selects the stage in EBX. The palette follows the stage on the stack, ret 8.
        static constexpr Symbol Select = { "D3DDevice::SetPalette", 0x0026B530, "53 8B 5C 24 08 56 8B 35 ? ? ? ? 8B 84 9E 98 0F 00 00", true };
    };

    /// Locations for RenderWareState.
    struct RenderWareState
    {
        /// RenderWareState::setVertexProgram.
        static constexpr Symbol SetVertexProgram = { "RenderWareState::setVertexProgram", 0x0002F400, "8B 44 24 04 39 05 ? ? ? ? 74 0B 50 A3 ? ? ? ? E8 ? ? ? ? C3", true };
        /// RenderWareState::setPixelProgram.
        static constexpr Symbol SetPixelProgram = { "RenderWareState::setPixelProgram", 0x0002F430, "8B 44 24 04 39 05 ? ? ? ? 74 15 50 A3 ? ? ? ? E8 ? ? ? ? A1 ? ? ? ? A3 ? ? ? ? C3", true };
        /// RenderWareState::open.
        static constexpr Symbol Open = { "RenderWareState::open", 0x0002DF30, "56 BE 01 00 00 00 57 33 FF B8 02 00 00 00 57", true };
        /// RenderWareState::current.
        static constexpr Symbol Current = { "RenderWareState::current", 0x002B2A48, "", false };
        /// RenderWareState::parameters.
        static constexpr Symbol Parameters = { "RenderWareState::parameters", 0x002B29D8, "", false };
    };

    /// Locations for Draw2D.
    struct Draw2D
    {
        /// Draw2D::state.
        static constexpr Symbol State = { "Draw2D::state", 0x002F3650, "", false };
        /// @note ApplyMaterial: mov eax, [esi*4+material]; cmp [esi*4+AppliedTextures], eax (0x29FB0).
        static constexpr Symbol Material = { "Draw2D::material", 0x0056EF30, "", false };
        /// Draw2D::appliedTextures.
        static constexpr Symbol AppliedTextures = { "Draw2D::appliedTextures", 0x002B29B8, "", false };
        /// Draw2D::appliedMaterial.
        static constexpr Symbol AppliedMaterial = { "Draw2D::appliedMaterial", 0x002F36EC, "", false };
        /// @note Clip: mov dword ptr [Clipping], 1 (0xD5002).
        static constexpr Symbol Clipping = { "Draw2D::clipping", 0x002F36D4, "", false };
        /// @note ApplyMaterial: mov eax, [edi*4+StageStateChangeCount]; mov eax, [StageStateChanges + edi*4 +
        ///       change*16]; mov ecx, [esi+StageStates]; mov [esi+StageStateChanged], 0 (0x29F40).
        static constexpr Symbol StageStates = { "Draw2D::stageStates", 0x0056EB00, "", false };
        /// Draw2D::stageStateChanged.
        static constexpr Symbol StageStateChanged = { "Draw2D::stageStateChanged", 0x0056ED20, "", false };
        /// Draw2D::stageStateChanges.
        static constexpr Symbol StageStateChanges = { "Draw2D::stageStateChanges", 0x0056E660, "", false };
        /// Draw2D::stageStateChangeCount.
        static constexpr Symbol StageStateChangeCount = { "Draw2D::stageStateChangeCount", 0x0056ED00, "", false };
        /// @note ApplyMaterial: mov esi, [edi*4+RenderStateChanges]; mov eax, [esi*4+RenderStates]; mov
        ///       [esi*4+RenderStateChanged], 0 (0x29F02); the count at [RenderStateChangeCount].
        static constexpr Symbol RenderStates = { "Draw2D::renderStates", 0x0056E860, "", false };
        /// Draw2D::renderStateChanged.
        static constexpr Symbol RenderStateChanged = { "Draw2D::renderStateChanged", 0x0056EF40, "", false };
        /// Draw2D::renderStateChanges.
        static constexpr Symbol RenderStateChanges = { "Draw2D::renderStateChanges", 0x0056F1E0, "", false };
        /// Draw2D::renderStateChangeCount.
        static constexpr Symbol RenderStateChangeCount = { "Draw2D::renderStateChangeCount", 0x0056EF20, "", false };
        /// Draw2D::textFont.
        static constexpr Symbol TextFont = { "Draw2D::textFont", 0x002F433C, "", false };
        /// @note Sets the 2D flags at 0x2F3694 and 0x2F3714; the front end's (0x121E7D) and the HUD's.
        /// @note USA 0xD9ADF calls this after computing the projection. 0x121A96 resumes the same state.
        static constexpr Symbol Restore = { "Draw2D::restore", 0x000D72A0, "A1 ? ? ? ? 53 56 57 33 DB 50 89 1D", true };
        /// @note Each selector compares ESI with its cached index, then tests the batch count before changing it.
        static constexpr Symbol SetAddressing = { "Draw2D::setAddressing", 0x000D5050, "3B 35 ? ? ? ? 0F 84 87 00 00 00 A1", true };
        /// Draw2D::setFiltering.
        static constexpr Symbol SetFiltering = { "Draw2D::setFiltering", 0x000D50F0, "3B 35 ? ? ? ? 0F 84 84 00 00 00 A1", true };
        /// Draw2D::setBlend.
        static constexpr Symbol SetBlend = { "Draw2D::setBlend", 0x000D5190, "3B 35 ? ? ? ? 0F 84 D7 00 00 00 A1", true };
        /// Draw2D::setPrimitive.
        static constexpr Symbol SetPrimitive = { "Draw2D::setPrimitive", 0x000D52D0, "3B 35 ? ? ? ? 0F 84 C2 00 00 00 A1", true };
        /// Draw2D::begin.
        static constexpr Symbol Begin = { "Draw2D::begin", 0x000D99A0, "83 EC 20 B8 01 00 00 00 53 33 C9 56 A3 ? ? ? ? A2", true };
        /// Draw2D::text.
        static constexpr Symbol Text = { "Draw2D::text", 0x000D9600, "55 8B EC 81 EC 9C 00 00 00 8B 45 0C 0F B7 00", true };
        /// @note The front end's from 0x121EDB.
        static constexpr Symbol End = { "Draw2D::end", 0x000D3740, "A1 ? ? ? ? 85 C0 8B 0D ? ? ? ? BA 01 00 00 00 75 18", true };
        /// Draw2D::clip.
        static constexpr Symbol Clip = { "Draw2D::clip", 0x000D4F10, "83 EC 1C 53 55 56 8B F0 A1 ? ? ? ? 85 C0 57 8B F9 76 05", true };
        /// @note Binds each stage's texture from the material at 0x56EF30 where it differs from what it last bound
        ///       (0x2B29B8).
        static constexpr Symbol ApplyMaterial = { "Draw2D::applyMaterial", 0x00029EF0, "51 A1 ? ? ? ? 53 55 33 DB 3B C3 56 57", true };
        /// @note The title's fade draws one over the whole screen.
        static constexpr Symbol SolidRectangle = { "Draw2D::solidRectangle", 0x000D71A0, "55 8B EC 83 EC 18 8B 45 08 8B 08 F3 0F 10 40 08 F3 0F 58 00", true };
    };

    /// Locations for Batch2D.
    struct Batch2D
    {
        /// @note The front end's draw tests VertexCount before its flush: mov eax, [0x2F3710] (0x121ECD).
        static constexpr Symbol VertexCount = { "Batch2D::vertexCount", 0x002F3710, "", false };
        /// Batch2D::vertices.
        static constexpr Symbol Vertices = { "Batch2D::vertices", 0x00563120, "", false };
        /// @note Apt's mask: movss [depth], xmm0 after it flushes (0xDA424).
        static constexpr Symbol Depth = { "Batch2D::depth", 0x002F3668, "", false };
        /// Batch2D::primitive.
        static constexpr Symbol Primitive = { "Batch2D::primitive", 0x002F3640, "", false };
        /// @note Where the material is about to change, and before Draw2D::end.
        static constexpr Symbol Flush = { "Batch2D::flush", 0x000D4C50, "F6 05 ? ? ? ? 10 75 15 56 57 B9 08 00 00 00 BE", true };
        /// Batch2D::solidRectangles.
        static constexpr Symbol SolidRectangles = { "Batch2D::solidRectangles", 0x000D6AA0, "55 8B EC 83 EC 24 53 56 57 8B F8 A1 ? ? ? ? BE 02 00 00 00", true };
        /// Batch2D::texturedStrip.
        static constexpr Symbol TexturedStrip = { "Batch2D::texturedStrip", 0x000D6850, "55 8B EC 83 EC 20 53 8B 5D 10 56 57 8B F8 83 3D ? ? ? ? 02 0F 84 ? ? ? ? E8 ? ? ? ? BE 03 00 00 00", true };
        /// Batch2D::texturedRectangles.
        static constexpr Symbol TexturedRectangles = { "Batch2D::texturedRectangles", 0x000D6C00, "55 8B EC 83 EC 20 53 8B 5D 10 56 57 8B F8 83 3D ? ? ? ? 02 0F 84 ? ? ? ? E8 ? ? ? ? BE 01 00 00 00", true };
    };

    /// Locations for PlayerHUD.
    struct PlayerHUD
    {
        /// PlayerHUD::anchors.
        static constexpr Symbol Anchors = { "PlayerHUD::anchors", 0x002AD968, "", false };
        /// PlayerHUD::middleHeight.
        static constexpr Symbol MiddleHeight = { "PlayerHUD::middleHeight", 0x002AD9BC, "", false };
    };

    /// Locations for Reticle.
    struct Reticle
    {
        /// @note The player's HUD gives it to the reticle it makes: mov [eax], 0x290F64 (0x1308FE).
        static constexpr Symbol Table = { "Reticle::table", 0x00290F64, "", false };
    };

    /// Locations for Pickups.
    struct Pickups
    {
        /// @note Drawn through Batch2D::TexturedRectangles by Draw2D::text (0xD987B).
        static constexpr Symbol Positions = { "Pickups::positions", 0x002EDB00, "", false };
        /// Pickups::coordinates.
        static constexpr Symbol Coordinates = { "Pickups::coordinates", 0x002EEAE0, "", false };
        /// Pickups::prompts.
        static constexpr Symbol Prompts = { "Pickups::prompts", 0x002AB72C, "", false };
        /// @note (placement, run): into the positions at 0x2EDB00 and the coordinates at 0x2EEAE0, which the HUD
        ///       keeps for the line's shadow and its face.
        static constexpr Symbol LayOutLine = { "Pickups::layOutLine", 0x0012C6F0, "55 8B EC 81 EC B4 00 00 00 8B 4D 0C 8B 51 04 53 56 33 F6 66 8B 32", true };
    };

    /// Locations for SoundStreams.
    struct SoundStreams
    {
        /// @note Called through a disc job's callback: (job, stream).
        static constexpr Symbol Closed = { "SoundStreams::closed", 0x00141040, "8B 44 24 04 8B 50 0C 53", true };
        /// SoundStreams::readFinished.
        static constexpr Symbol ReadFinished = { "SoundStreams::readFinished", 0x00141090, "8B 44 24 04 8B 50 0C 56", true };
        /// @note sub esp, 0x118; push ebp; mov ebp, [esp+0x120]; mov eax, [ebp+0x2C0].
        static constexpr Symbol Service = { "SoundStreams::service", 0x00147900, "81 EC 18 01 00 00 55 8B AC 24 20 01 00 00 8B 85 C0 02 00 00", true };
    };

    /// Locations for Kernel.
    struct Kernel
    {
        /// @note An import, which no code shows.
        static constexpr Symbol MmAllocateContiguousMemory = { "Kernel::MmAllocateContiguousMemory", 0x80000000 | 165, "", true };
    };

    /// Locations for StringTable.
    struct StringTable
    {
        /// @note StringTable::Lookup is called on it (0x11A695).
        static constexpr Symbol Current = { "StringTable::current", 0x002D45D8, "", false };
        /// StringTable::hashTable.
        static constexpr Symbol HashTable = { "StringTable::hashTable", 0x002AC908, "", false };
        /// @note Thiscall, ret 4: the string with the ID in the language tables at +0xCE8, of which there are 11;
        ///       null while the table is not loaded (the byte at 0x2F3B0E).
        static constexpr Symbol Lookup = { "StringTable::lookup", 0x001F3A80, "A0 ? ? ? ? 84 C0 53 8B 5C 24 08 75 06 33 C0 5B C2 04 00 56 57 8B F1", true };
    };

    /// Locations for ConfirmWarning.
    struct ConfirmWarning
    {
        /// ConfirmWarning::title.
        static constexpr Symbol Title = { "ConfirmWarning::title", 0x002EC600, "", false };
        /// ConfirmWarning::body.
        static constexpr Symbol Body = { "ConfirmWarning::body", 0x002EC8F8, "", false };
        /// @note push esi; xor edx, edx; test ebx, ebx.
        static constexpr Symbol SetText = { "ConfirmWarning::setText", 0x0011A4A0, "56 33 D2 85 DB 57 8B F8 8B CB 74", true };
    };

    /// gpPool.
    inline constexpr Symbol GpPool = { "gpPool", 0x002EC988, "", false };
    /// gAptActionInterpreter.
    inline constexpr Symbol GAptActionInterpreter = { "gAptActionInterpreter", 0x00562C08, "", false };
    /// @note FrontEnd::RebuildText runs while it is 1.
    inline constexpr Symbol AptReady = { "aptReady", 0x002ED408, "", false };
    /// aptTick.
    inline constexpr Symbol AptTick = { "aptTick", 0x002EC9C8, "", false };
    /// @note Castaway's AptUserFunctions; installAptFuncs stores each, AptInitialize keeps the pointer at
    ///       0x2F4304.
    inline constexpr Symbol GAptFuncs = { "gAptFuncs", 0x00562B58, "", false };
    /// @note 42 stores into gAptFuncs, then ret; given by its address alone, as no short code tells those stores
    ///       apart.
    inline constexpr Symbol InstallAptFuncs = { "installAptFuncs", 0x00121CB0, "", true };
    /// @note Makes an AptString of each argument and pushes them on the interpreter's stack, then strcpy's the
    ///       result.
    inline constexpr Symbol AptCallFunction = { "AptCallFunction", 0x00101420, "81 EC 94 00 00 00 85 C0 53 56 57 74", true };
    /// @note Which Castaway's Apt no longer has: pushes its arguments on the interpreter's stack as they are,
    ///       each AddRef'd (0x10130A).
    inline constexpr Symbol AptCallFunctionWithValues = { "AptCallFunctionWithValues", 0x00101260, "81 EC 88 00 00 00 85 C0 53 55 56 57 74 ? 50 8D 5C 24 14 E8", true };
    /// @note Which Castaway's Apt no longer has: through SetVariable (0x101881).
    inline constexpr Symbol AptSetVariable = { "AptSetVariable", 0x00101790, "51 53 56 8B 35 ? ? ? ? 33 DB 3B F3 57 0F 84", true };
    /// @note Walks gpPool's levels.
    inline constexpr Symbol AptGetAnimationAtLevel = { "AptGetAnimationAtLevel", 0x000F3E20, "57 8B F8 A1 ? ? ? ? 85 C0 0F 84", true };
    /// @note The front end calls it each update at 0x124625.
    inline constexpr Symbol AptAdvance = { "AptAdvance", 0x00112520, "55 8B EC 83 E4 F8 81 EC 84 01 00 00 53 56 57 33 C0 B9 60 00 00 00", true };
    /// @note Thiscall, ret 8; the front end calls it at 0x121EC1.
    inline constexpr Symbol AptDisplay = { "AptDisplay", 0x0010B400, "81 EC 84 00 00 00 8B 01 8B 08 A0 ? ? ? ? 55 56 33 F6", true };
    /// @note mov eax, the version text at 0x2942E4.
    inline constexpr Symbol AptGetVersion = { "AptGetVersion", 0x000E1EF0, "B8 ? ? ? ? C3 CC CC CC CC CC CC CC CC CC CC 56 C6", true };
    /// @note Copies the 0x3C bytes of AptInitParmsT to 0x2AEA3C and keeps &gAptFuncs at 0x2F4304.
    inline constexpr Symbol AptInitialize = { "AptInitialize", 0x0010CA20, "83 EC 3C 53 55 8B 6C 24 48 8D", true };
    /// AptShutdown.
    inline constexpr Symbol AptShutdown = { "AptShutdown", 0x0010D420, "A1 ? ? ? ? 55 33 ED 3B C5 56 C6", true };
    /// @note The front end passes 0x8000, 0x2000, 0x8000 and 0x2000 (0x12203C).
    inline constexpr Symbol AptAllocatorInitialize = { "AptAllocatorInitialize", 0x000E62A0, "56 E8 ? ? ? ? 6A 20", true };
    /// AptAllocatorShutdown.
    inline constexpr Symbol AptAllocatorShutdown = { "AptAllocatorShutdown", 0x000E6220, "53 8B 1D ? ? ? ? 8B 43", true };
    /// @note pfnLoadAnimation (0x121C30) calls it.
    inline constexpr Symbol AptCompleteAnimationAsyncLoad = { "AptCompleteAnimationAsyncLoad", 0x0010BB30, "85 FF 53 55 8B 6C", true };
    /// @note 21 callers; the level unload at 0x122280 loads "Empty".
    inline constexpr Symbol AptLoadMovie = { "aptLoadMovie", 0x00110760, "51 53 56 50 8D 5C 24 0C E8 ? ? ? ? 8B 74 24 08 51", true };
    /// @note Its callers pass "Main._currentframe", "%s._visible" and "%s.%s".
    inline constexpr Symbol AptGetVariable = { "aptGetVariable", 0x00101720, "51 53 56 50 8D 5C 24 0C E8 ? ? ? ? 6A", true };

    /// Locations for Allocator.
    struct Allocator
    {
        /// @note The C runtime's heap: malloc(size), realloc(block, size), free(block).
        static constexpr Symbol Malloc = { "Allocator::malloc", 0x000A1E2F, "FF 35 ? ? ? ? FF 74 24 08 E8 ? ? ? ? 59 59 C3", true };
        /// Allocator::realloc.
        static constexpr Symbol Realloc = { "Allocator::realloc", 0x000A394A, "6A 10 68 ? ? ? ? E8 ? ? ? ? 33 FF 39 7D 08", true };
        /// Allocator::free.
        static constexpr Symbol Free = { "Allocator::free", 0x000A3791, "6A 0C 68 ? ? ? ? E8 ? ? ? ? 33 F6 39 75 08", true };
        /// @note Twenty-nine callers, the prop constructors among them (0x1CFFEB, 0x1D1814), which pass the arenas at 0x2D12E8.
        static constexpr Symbol Reserve = { "Allocator::reserve", 0x001F3FC0, "56 8B F0 8A 86 70 03 00 00 84 C0 75 28 A1", true };
    };

    /// Locations for SoundSystem.
    struct SoundSystem
    {
        /// SoundSystem::current.
        static constexpr Symbol Current = { "SoundSystem::current", 0x002D0D60, "", false };
    };

    /// Locations for FrontEndState.
    struct FrontEndState
    {
        /// @note Slot 0 of the state's vtable at 0x295314, which Game+0x20220 holds: registers StartGame and its kin,
        ///       then slot 1 of the 14 groups (0x20F470 to 0x20F4EB).
        static constexpr Symbol Enter = { "FrontEndState::enter", 0x0020F280, "55 8B EC 83 E4 F0 51 53 8B D9 8B 43 04", true };
        /// @note Slot 1; calls slot 2 of the groups that update.
        static constexpr Symbol Update = { "FrontEndState::update", 0x0020ECF0, "55 8B EC 83 E4 F8 83 EC 10 53", true };
        /// @note Slot 3.
        static constexpr Symbol Leave = { "FrontEndState::leave", 0x0020CFC0, "55 8B EC 83 E4 F8 53 55 56 57 8B", true };
    };

    /// Locations for RenderCamera.
    struct RenderCamera
    {
        /// @note The world's camera: the camera's view at +0x740 is the display's camera's target while the player
        ///       plays (0x15A960); the zoom's update reads Active (0x1BB2BF).
        static constexpr Symbol Begin = { "RenderCamera::begin", 0x0002B830, "55 8B EC 83 E4 F0 83 EC 4C 56 8B 75 0C 89 35 ? ? ? ? 8B 46 04 50", true };
    };

    /// Locations for CameraState.
    struct CameraState
    {
        /// CameraState::select.
        static constexpr Symbol Select = { "CameraState::select", 0x0016F770, "55 8B EC 83 E4 F0 83 EC 48 8B 42 58 89 44 24 04 8B 40 04 8B 88 80 00 00 00", true };
    };

    /// Locations for Camera.
    struct Camera
    {
        /// Camera::current.
        static constexpr Symbol Current = { "Camera::current", 0x002D12B8, "", false };
    };

    /// Locations for GameCamera.
    struct GameCamera
    {
        /// @note and esp, -16; sub esp, 0x98; the display's camera in EDI.
        static constexpr Symbol Update = { "GameCamera::update", 0x000D2F40, "55 8B EC 83 E4 F0 81 EC 98 00 00 00 53", true };
    };

    /// Locations for DrawList.
    struct DrawList
    {
        /// @note mov eax, [esi+4]; test eax, eax: the list in ESI.
        static constexpr Symbol Draw = { "DrawList::draw", 0x00176F60, "8B 46 04 85 C0 74 13 8B 4E", true };
    };

    /// Locations for Loadout.
    struct Loadout
    {
        /// @note Called at 0x1EB834 with the loadout at the world's +0x3F0.
        static constexpr Symbol Save = { "Loadout::save", 0x001C8D20, "55 8B EC 83 E4 F0 83 EC 18 8B 0D", true };
        /// @note Clears Ammo at [esi+0x14] first; called at 0x1DECE0.
        static constexpr Symbol SetDefault = { "Loadout::setDefault", 0x001B7800, "33 C0 89 46 14 89 46 18 89 46 1C", true };
    };

    /// Locations for MissionObjects.
    struct MissionObjects
    {
        /// @note The mission update at 0x1F1298 reads the table before calling 0x1E7FF0.
        static constexpr Symbol Current = { "MissionObjects::current", 0x002D45D0, "", false };
        /// MissionObjects::updateContinuous.
        static constexpr Symbol UpdateContinuous = { "MissionObjects::updateContinuous", 0x001B8D50, "8B 46 48 53 8B 1D ? ? ? ? 55 8B 6C 24 0C 83 C3 30 85 C0 57 74 37", true };
        /// MissionObjects::clearTarget.
        static constexpr Symbol ClearTarget = { "MissionObjects::clearTarget", 0x001B7E60, "8B 89 78 03 00 00 BA 01 00 00 00 53 D3 E2 8B 48 70", true };
        /// MissionObjects::findTarget.
        static constexpr Symbol FindTarget = { "MissionObjects::findTarget", 0x001B7EF0, "53 55 8B 6C 24 0C 56 57 8B F8 8B 5F 70 85 DB 74 2B 0F B7 77 14", true };
        /// MissionObjects::findArea.
        static constexpr Symbol FindArea = { "MissionObjects::findArea", 0x001B7F70, "53 55 8B 6C 24 0C 56 57 8B F8 8B 5F 48 85 DB 74 2B 0F B7 37", true };
        /// MissionObjects::update.
        static constexpr Symbol Update = { "MissionObjects::update", 0x001E7FF0, "51 A1 ? ? ? ? 83 C0 30 53 89 44 24 04 8B 46 48 55 33 DB 3B C3 57 BD 03 00 00 00", true };
        /// MissionObjects::findOrder.
        static constexpr Symbol FindOrder = { "MissionObjects::findOrder", 0x001BA9B0, "53 55 56 8B 70 7C 33 C9 85 F6 57 7E 23 8B 58 3C", true };
    };

    /// Locations for FormationMember.
    struct FormationMember
    {
        /// FormationMember::destination.
        static constexpr Symbol Destination = { "FormationMember::destination", 0x001A0050, "55 8B EC 83 E4 F0 81 EC A4 00 00 00 53 8B 5D 08 56", true };
    };

    /// Locations for AINavigation.
    struct AINavigation
    {
        /// @note 0x1B0F90 checks the aligned point in ESI from the character reached via the navigation owner.
        static constexpr Symbol CanStep = { "AINavigation::canStep", 0x001AF3A0, "8B 81 10 03 00 00 8B 80 8C 00 00 00 05 A0 00 00 00 51 E8 ? ? ? ? C3", true };
        /// @note The sidestep at 0x1B0CBB passes navigation in EAX, point in EDI and one for direct movement.
        static constexpr Symbol Step = { "AINavigation::step", 0x0018D6E0, "F3 0F 10 05 ? ? ? ? 56 8B F0 8B 86 10 03 00 00 C6 80 E4 06 00 00 00", true };
    };

    /// Locations for ThreatList.
    struct ThreatList
    {
        /// ThreatList::nearest.
        static constexpr Symbol Nearest = { "ThreatList::nearest", 0x001C2F30, "55 8B EC 83 E4 F0 83 EC 24 8B 15 ? ? ? ? F3 0F 10 51 0C 0F 28 21", true };
        /// ThreatList::gather.
        static constexpr Symbol Gather = { "ThreatList::gather", 0x001C30D0, "55 8B EC 83 E4 F0 83 EC 24 53 56 57 8B 3D ? ? ? ? 8B 87 B4 79 00 00", true };
    };

    /// Locations for CharacterList.
    struct CharacterList
    {
        /// CharacterList::insert.
        static constexpr Symbol Insert = { "CharacterList::insert", 0x001B6770, "8B 46 04 57 33 FF 85 C0 7E 16 8B 46 0C 8D 49 00 83 38 00 74 0F 8B 4E 04", true };
    };

    /// Locations for Soldier.
    struct Soldier
    {
        /// Soldier::initialize.
        static constexpr Symbol Initialize = { "Soldier::initialize", 0x001E03D0, "55 8B EC 83 E4 F0 83 EC 08 56 57 8B C3 E8 ? ? ? ? 8B 03 8B CB", true };
    };

    /// Locations for SoldierRig.
    struct SoldierRig
    {
        /// SoldierRig::initialize.
        static constexpr Symbol Initialize = { "SoldierRig::initialize", 0x0017EAE0, "55 8B EC 83 E4 F0 83 EC 18 0F 57 C0 83 C8 FF 53 33 DB 57 89", true };
    };

    /// Locations for AnimationStorage.
    struct AnimationStorage
    {
        /// AnimationStorage::current.
        static constexpr Symbol Current = { "AnimationStorage::current", 0x002D12C8, "", false };
    };

    /// Locations for BehaviourGroup.
    struct BehaviourGroup
    {
        /// BehaviourGroup::construct.
        static constexpr Symbol Construct = { "BehaviourGroup::construct", 0x001979E0, "83 EC 14 A1 ? ? ? ? 53 56 57 33 DB 89 44 24 18 89 5C 24 14 55 EB 08", true };
        /// BehaviourGroup::release.
        static constexpr Symbol Release = { "BehaviourGroup::release", 0x00189970, "55 8B 6C 24 08 8B 85 C4 00 00 00 48 56 57 8B BD 44 03 00 00 74 0F", true };
        /// BehaviourGroup::initialize.
        static constexpr Symbol Initialize = { "BehaviourGroup::initialize", 0x001AE8D0, "83 EC 08 53 55 33 DB 57 89 9E 40 0A 00 00 89 9E 44 0A 00 00 33 FF", true };
    };

    /// Locations for CharacterPool.
    struct CharacterPool
    {
        /// CharacterPool::create.
        static constexpr Symbol Create = { "CharacterPool::create", 0x001AF880, "55 8B EC 83 E4 F0 83 EC 68 A1 ? ? ? ? 53 8B 5D 30 56 8B B0 DC 2C 02 00", true };
        /// CharacterPool::makeRoom.
        static constexpr Symbol MakeRoom = { "CharacterPool::makeRoom", 0x001E6860, "8B 82 B4 79 00 00 8B 8A B8 79 00 00 81 C2 B0 79", true };
        /// CharacterPool::release.
        static constexpr Symbol Release = { "CharacterPool::release", 0x001DA1A0, "A1 ? ? ? ? 53 55 8B 6C 24 10 56 57 50 8B DD", true };
        /// CharacterPool::releaseUnit.
        static constexpr Symbol ReleaseUnit = { "CharacterPool::releaseUnit", 0x001DA2F0, "8B 86 B4 79 00 00 57 33 FF 85 C0 7E 2A 8D 49 00 8B 86 BC 79 00 00", true };
        /// CharacterPool::current.
        static constexpr Symbol Current = { "CharacterPool::current", 0x002D1980, "", false };
    };

    /// Locations for CharacterSpawn.
    struct CharacterSpawn
    {
        /// CharacterSpawn::spawn.
        static constexpr Symbol Spawn = { "CharacterSpawn::spawn", 0x001B3030, "8B 46 44 8B 56 40 0F B6 4E 14 53 8B 5E 10 57 8B", true };
        /// @note Dispatches by definition kind, ret 0x14.
        static constexpr Symbol Create = { "CharacterSpawn::create", 0x001B2BC0, "8B 44 24 08 55 8B 28 83 FD 09 56 8B 74 24 0C", true };
        /// @note Seven callers, one for each enemy kind's branch of Create and the dispatcher's (0x1B278F to 0x1B29AF).
        static constexpr Symbol Enlist = { "CharacterSpawn::enlist", 0x001B2640, "8B 15 ? ? ? ? 57 0F B6 7E 57 E8 ? ? ? ? 84 C0 75 06 33 C0 5F C2 2C 00", true };
        /// @note Called at 0x1E1900 with the record in EAX and the object made for it in ECX.
        static constexpr Symbol Initialize = { "CharacterSpawn::initialize", 0x00189160, "8B 54 24 08 0F 57 C0 53 56 8B F0 8B 44 24 0C 89 41 08", true };
        /// @note Called at 0x1E824A and 0x1E826F over the two lists of spawns.
        static constexpr Symbol Update = { "CharacterSpawn::update", 0x001B3070, "56 8B F0 8A 46 28 84 C0 0F 84 A3 00 00 00 8B 46 2C", true };
        /// CharacterSpawn::methods.
        static constexpr Symbol Methods = { "CharacterSpawn::methods", 0x0028EEF0, "", false };
    };

    /// Locations for Bullet.
    struct Bullet
    {
        /// Bullet::step.
        static constexpr Symbol Step = { "Bullet::step", 0x001E26E0, "55 8B EC 83 E4 F0 83 EC 64 53 56 8B F0 8A 86 88 00 00 00", true };
    };

    /// Locations for BulletPool.
    struct BulletPool
    {
        /// @note Called by the world at 0x1F1222. Reads the world delta at +0x1C, then steps 36 shots at +0x20 and 16 at +0x6E0.
        static constexpr Symbol Update = { "BulletPool::update", 0x001E28C0, "A1 ? ? ? ? F3 0F 10 40 1C 53 55 8B 6C 24 0C 56 F3 0F 11 44 24 10", true };
        /// BulletPool::spawn.
        static constexpr Symbol Spawn = { "BulletPool::spawn", 0x001DB7B0, "55 8B EC 83 E4 F0 83 EC 0C 56 8B F2 33 C0 81 C6 E0 06 00 00", true };
    };

    /// Locations for HoldOrder.
    struct HoldOrder
    {
        /// @note Stored at 0x1D85AA as the object of a kind 55 record is made.
        static constexpr Symbol Methods = { "HoldOrder::methods", 0x0028F06C, "", false };
    };

    /// Locations for UnitAction.
    struct UnitAction
    {
        /// UnitAction::type27.
        static constexpr Symbol Type27 = { "UnitAction::type27", 0x0028F0B8, "", false };
        /// UnitAction::type39.
        static constexpr Symbol Type39 = { "UnitAction::type39", 0x0028EB18, "", false };
        /// UnitAction::type40.
        static constexpr Symbol Type40 = { "UnitAction::type40", 0x0028EAA4, "", false };
        /// UnitAction::type41.
        static constexpr Symbol Type41 = { "UnitAction::type41", 0x0028F110, "", false };
        /// UnitAction::type42.
        static constexpr Symbol Type42 = { "UnitAction::type42", 0x0028F0CC, "", false };
    };

    /// Locations for CharacterModels.
    struct CharacterModels
    {
        /// CharacterModels::relocate.
        static constexpr Symbol Relocate = { "CharacterModels::relocate", 0x000B5E10, "8B 57 1C 8B 4F 2C 8B 47 30 53 8B 5F 24 55 8B 6F 20 56 8B 77 28 03 D7", true };
        /// CharacterModels::typeKeys.
        static constexpr Symbol TypeKeys = { "CharacterModels::typeKeys", 0x00288A10, "", false };
    };

    /// Locations for ScriptObject.
    struct ScriptObject
    {
        /// @note Calls vtable +8 of each of the links with the instigator.
        static constexpr Symbol FireLinks = { "ScriptObject::fireLinks", 0x001B48A0, "57 8B F9 8A 47 14 84 C0 74 2B 56 33 F6 84 C0 76 23 53", true };
    };

    /// Locations for TargetRecord.
    struct TargetRecord
    {
        /// @note Reads the targets' list at [ebp+8] and writes the score at [edi+0xC]; ret 4.
        static constexpr Symbol ScoreTargets = { "TargetRecord::score", 0x00193CF0, "55 8B EC 83 E4 F0 83 EC 48 8B 45 08 8B", true };
    };

    /// Locations for WeaponInstance.
    struct WeaponInstance
    {
        /// @note Frees the fire modes at [ebx+0xF4] and [ebx+0xF8], then clears them and the owner at [ebx+0xF0]
        ///       (0x1C2AD6).
        static constexpr Symbol Release = { "WeaponInstance::release", 0x001C2A30, "8B 93 F4 00 00 00 55", true };
        /// @note Stores the owner at [esi+0xF0] and the number at [esi], the definition at +0xE8 and its optics at
        ///       +0xEC (0x1C9FA9 to 0x1CA054).
        static constexpr Symbol Initialize = { "WeaponInstance::initialize", 0x001C9FA0, "0F 57 C0 53 33 DB 56 8B", true };
        /// @note Nothing calls it; its code is also inlined in the take (0x1E2AC2) and the respawn (0x1DF038).
        static constexpr Symbol SetRounds = { "WeaponInstance::setRounds", 0x001BB0A0, "66 85 C9 8B 90 F4 00 00 00 66 89 4A 18 75 21 8B", true };
        /// @note push ecx; push ebx; push ebp; mov ebp, [esp+0x10]. Returns with ret 0x20.
        static constexpr Symbol Melee = { "WeaponInstance::melee", 0x001E2D80, "55 8B EC 83 E4 F0 81 EC AC 00 00 00 8B 86 F0 00 00 00 83 B8 C4 00 00 00 02", true };
        /// WeaponInstance::updateFire.
        static constexpr Symbol UpdateFire = { "WeaponInstance::updateFire", 0x001EEFD0, "51 53 55 8B 6C 24 10 8A D8 8B 85 F0", true };
    };

    /// Locations for HUDList.
    struct HUDList
    {
        /// @note Ret 4; the player's from 0x13C02A; calls each item's draw at 0x2139D.
        static constexpr Symbol Draw = { "HUDList::draw", 0x000DA4B0, "53 55 56 57 8B F9 8B F0 E8 ? ? ? ? BB 40 00 00 00 33 ED", true };
    };

    /// Locations for Movie.
    struct Movie
    {
        /// Movie::load.
        static constexpr Symbol Load = { "Movie::load", 0x000D3620, "83 EC 10 53 56 8B F0 8B 47 48 48", true };
    };

    /// Locations for MoviePlayer.
    struct MoviePlayer
    {
        /// MoviePlayer::preparePath.
        static constexpr Symbol PreparePath = { "MoviePlayer::preparePath", 0x001F3630, "57 8D 46 44 68 ? ? ? ? 50 E8", true };
    };

    /// Locations for MovieStream.
    struct MovieStream
    {
        /// MovieStream::open.
        static constexpr Symbol Open = { "MovieStream::open", 0x0023EC4D, "55 8B EC 83 EC 20 53 56 57", true };
    };

    /// Locations for D3DDevice.
    struct D3DDevice
    {
        /// D3DDevice::SetTexture.
        static constexpr Symbol SetTexture = { "D3DDevice::SetTexture", 0x0026B370, "83 EC 08 53 8B 5C 24 10 55 8B 2D ? ? ? ? 57", true };
    };

    /// Locations for AnimationController.
    struct AnimationController
    {
        /// @note sub esp, 8; push ebp; mov ebp, [esp+0x10]. Returns with ret 4.
        static constexpr Symbol Update = { "AnimationController::update", 0x0017B130, "83 EC 08 55 8B 6C 24 10 33 C0 8B CD", true };
    };

    /// Locations for CampaignProgress.
    struct CampaignProgress
    {
        /// @note StartLevel compares its entries' Unlocked through 0x2D0D9E (0x124D2E); the image applies to it with
        ///       EDX = 0x2D0D80 (0x1FB3A9).
        static constexpr Symbol Live = { "CampaignProgress::live", 0x002D0D80, "", false };
    };

    /// Locations for Completion.
    struct Completion
    {
        /// @note movsx through 0x28AF7C to 0x28AF7F by difficulty and mission (0x11C4E3).
        static constexpr Symbol Weights = { "Completion::weights", 0x0028AF7C, "", false };
        /// @note mulss with the completion's sum (0x11C570).
        static constexpr Symbol RankScale = { "Completion::rankScale", 0x0028B51C, "", false };
    };

    /// Locations for ImpactSound.
    struct ImpactSound
    {
        /// @note Refuses a request once the player's count reaches 0x40, then copies it in 0x50-byte steps.
        static constexpr Symbol Queue = { "ImpactSound::queue", 0x0013FF80, "55 8B EC 83 E4 F0 83 EC 0C 8B 82 10 24 00 00 83 F8 40 56 73 ? 8B 31", true };
        /// @note Skips the sounds already silent (0x1459EA) and keeps the sample's index at +0x40 (0x145A24).
        static constexpr Symbol Resolve = { "ImpactSound::resolve", 0x001459D0, "8B 87 10 24 00 00 83 EC 20 53 33 DB 85 C0 76 ? 56 8D B7 14 01 00 00 80 3E 00", true };
        /// @note Gathers which of the player's 0x80 slots are clear (+0x14E8, 0x1C-byte steps) before reading the queue.
        static constexpr Symbol Play = { "ImpactSound::play", 0x0014E790, "81 EC 90 00 00 00 53 33 DB 55 33 ED C6 44 24 0B 00 89 5C 24 0C 33 C0 8D 8E E8 14 00 00", true };
    };

    /// Locations for ExplosionSound.
    struct ExplosionSound
    {
        /// @note Reads the position from the stack (0x1427A1), unlike Request, and keeps the rank at +0x1DE4.
        static constexpr Symbol Announce = { "ExplosionSound::announce", 0x00142780, "55 8B EC 83 E4 F0 83 EC 20 83 F9 06 0F 84 ? ? ? ? A1 ? ? ? ? 8B 80 80 D3 00 00 0F 28 48 40 8B 45 08 0F 28 00", true };
        /// @note Reads the position from ESI (0x142851) and keeps the rank at +0x1DE0 and the position at +0x1DD0.
        static constexpr Symbol Request = { "ExplosionSound::request", 0x00142830, "55 8B EC 83 E4 F0 83 EC 20 83 F9 06 0F 84 ? ? ? ? A1 ? ? ? ? 8B 80 80 D3 00 00 0F 28 48 40 0F 28 06", true };
        /// @note Returns at once unless the frame asked for an explosion (+0x1E56), then checks the announcement (+0x1E57).
        static constexpr Symbol Start = { "ExplosionSound::start", 0x0014CF20, "55 8B 6C 24 08 8A 85 56 1E 00 00 84 C0 0F 84 ? ? ? ? 80 BD 57 1E 00 00 01", true };
        /// @note Finds a free part of 16 (+0x400, 0x30-byte steps) and adds the delay to the level's time (0x13E9AE).
        static constexpr Symbol Schedule = { "ExplosionSound::schedule", 0x0013E970, "55 8B EC 83 E4 F0 83 EC 0C A1 ? ? ? ? F3 0F 10 40 20 56 33 C0 8D 8A 00 04 00 00", true };
        /// @note Finds the EXPBASS sound by its key (0x14DF29) before filling a one-shot request.
        static constexpr Symbol Bass = { "ExplosionSound::bass", 0x0014DF10, "55 8B EC 83 E4 F0 81 EC C8 00 00 00 0F 57 C0 56 57 8B 3D ? ? ? ? 6A 00 68 ? ? ? ? 8D 47 08 50", true };
    };

    /// Locations for Hearing.
    struct Hearing
    {
        /// @note Returns at once for a loudness of zero or less (0x195454), then passes EBX, ESI and EDI to its helpers.
        static constexpr Symbol Register = { "Hearing::register", 0x00195450, "51 0F 57 C0 0F 2F 44 24 08 55 8B 6C 24 10 73 ? 8B 44 24 0C 55 50 53 8B D7 8B CE E8", true };
    };

    /// Locations for FireMode.
    struct FireMode
    {
        /// @note Compares the shooter's controller type with 2 before anything else (0x1DBD6A).
        static constexpr Symbol Fire = { "FireMode::fire", 0x001DBD50, "55 8B EC 83 E4 F0 81 EC E4 02 00 00 53 8B 5D 08 56 8B 73 04 8B 86 F0 00 00 00 83 B8 C4 00 00 00 02", true };
    };

    /// Locations for AmbientPlayer.
    struct AmbientPlayer
    {
        /// @note The four-way scan of occupancy bytes ends at 0x13D6F1.
        static constexpr Symbol Register = { "AmbientPlayer::register", 0x0013D6C0, "33 C0 8A 94 01 80 18 00 00 84 D2 74 36 8A 94 08 81 18 00 00 84 D2 74 20", true };
        /// @note Same 0x60-byte step and virtual stop at +8 as the unit cleanup at 0x1EB3A0.
        static constexpr Symbol Reset = { "AmbientPlayer::reset", 0x0013D730, "55 8B 6C 24 08 56 57 33 FF 8D B5 84 00 00 00 90 C6 84 2F 80 18 00 00", true };
    };

    /// Locations for PassBySound.
    struct PassBySound
    {
        /// @note Copies both ends with movaps before working out the closest approach (0x151479).
        static constexpr Symbol BulletBy = { "PassBySound::bulletBy", 0x00151470, "55 8B EC 83 E4 F0 83 EC 60 0F 28 00 0F 28 09 0F 29 44 24 40 0F 29 4C 24 30 0F 5C C8", true };
        /// @note Registered with its name by the tuning (0x144A6B onwards); the bullet-by pushes it three times (0x14DEC2).
        static constexpr Symbol FrontGain = { "PassBySound::frontGain", 0x002F3CB8, "", false };
        /// @note Pushed once by the bullet-by (0x14DEBC).
        static constexpr Symbol LFEGain = { "PassBySound::lfeGain", 0x002AB3AC, "", false };
        /// @note Pushed twice by the bullet-by (0x14DEB5).
        static constexpr Symbol SurroundGain = { "PassBySound::surroundGain", 0x002AB3B0, "", false };
        /// @note Read as a byte and pushed zero-extended by the bullet-by (0x14DEAE).
        static constexpr Symbol OverridePan = { "PassBySound::overridePan", 0x002AB3B4, "", false };
    };

    /// Locations for SoundChannelPool.
    struct SoundChannelPool
    {
        /// @note Reads the pool's count at +0x240 and steps its slots from +0x4 by 0xC (0xBAA01, 0xBAA18).
        static constexpr Symbol Acquire = { "SoundChannelPool::acquire", 0x000BAA00, "53 8B 98 40 02 00 00 55 56 57 33 FF 33 F6 33 ED 85 DB 0F 8E ? ? ? ? 8D 50 04", true };
        /// @note Reads the pool's count at +0x240 and steps its slots from +0x4 by 0xC, as Acquire (0xBAB25, 0xBAB33).
        static constexpr Symbol Update = { "SoundChannelPool::update", 0x000BAB20, "55 8B 6C 24 08 8B 85 40 02 00 00 57 33 FF 85 C0 7E ? 56 8D 75 04", true };
    };

    /// Locations for PlayRequest.
    struct PlayRequest
    {
        /// @note Play reads its sample (0xBC89F), gain (0xBC8C9) and distances (0xBC9A9, 0xBC9DE) here.
        static constexpr Symbol Defaults = { "PlayRequest::defaults", 0x005652D0, "", false };
    };

    /// Locations for SoundChannel.
    struct SoundChannel
    {
        /// @note Hands the request in ESI and the culler in EDI to its check before anything else (0xBC873).
        static constexpr Symbol Play = { "SoundChannel::play", 0x000BC860, "83 EC 0C 53 8B 5C 24 18 55 8B 6C 24 18 56 57 8B F8 8B F3 E8 ? ? ? ? 84 C0 75 0A", true };
        /// @note Stores each gain through the channel's gains at +0x3C by the bin index at +0x44 onwards (0xB7EBB).
        static constexpr Symbol SetSpeakerGains = { "SoundChannel::setSpeakerGains", 0x000B7EB0, "8A 46 32 84 C0 0F 84 ? ? ? ? 8B 44 24 04 0F B6 4E 44 8B 56 3C 50 51 52 E8", true };
    };

    /// Locations for SoundSample.
    struct SoundSample
    {
        /// @note The bank's samples point at it (0x28C518 holds 0x13AE0, which reads the wave's flags).
        static constexpr Symbol Table = { "SoundSample::table", 0x0028C518, "", false };
    };

    /// Locations for SoundDictionary.
    struct SoundDictionary
    {
        /// @note Called at 0x145828 for each of a voice's samples, ret 4 at 0xBB27A.
        static constexpr Symbol Search = { "SoundDictionary::search", 0x000BB1A0, "83 EC 0C 8B 8E 30 10 00 00 85 C9 55 57 C7 44 24 08", true };
    };

    /// Locations for GunSoundTable.
    struct GunSoundTable
    {
        /// @note Reads the world's level data at +0x5B30 and picks a voice at 0x13D530, ret 0x14 at 0x13FD91.
        static constexpr Symbol Find = { "GunSoundTable::find", 0x0013FD40, "A1 ? ? ? ? 8B 88 30 5B 00 00 8B 51 08 53 56 33 C0 85 D2", true };
    };

    /// Locations for WaveFormat.
    struct WaveFormat
    {
        /// @note The GUID BLACK's PCM waves point at (0x1413C3); ADPCM's is at 0x286180.
        static constexpr Symbol PCM = { "WaveFormat::pcm", 0x00286150, "", false };
        /// @note The fourth nonzero codec index in the driver's GUID table, used in first-person weapon banks.
        static constexpr Symbol ADPCM = { "WaveFormat::adpcm", 0x00286180, "", false };
    };

    /// Locations for SoundQueue.
    struct SoundQueue
    {
        /// @note Takes a voice from the free list and returns a ticket even when starting the voice failed.
        static constexpr Symbol Submit = { "SoundQueue::submit", 0x000BD490, "8B 86 20 20 00 00 53 8B 5C 24 08 55 57 33 FF 85 C0 76 15 48 89 86 20 20 00 00", true };
    };

    /// Locations for Wave.
    struct Wave
    {
        /// @note Passes its arguments on to the driver's creation with the Xbox's wave driver, 0x2C2C38, first.
        static constexpr Symbol Create = { "Wave::create", 0x0008CE30, "8B 44 24 14 8B 4C 24 10 8B 54 24 0C 50 8B 44 24 0C 51 8B 4C 24 0C 52 50 51 68 ? ? ? ? E8 ? ? ? ? 83 C4 18 C3", true };
        /// @note Calls the driver's free through the wave's +0xC first (0x7EDB5).
        static constexpr Symbol Destroy = { "Wave::destroy", 0x0007EDB0, "56 8B 74 24 08 8B 46 0C 8B 40 10 85 C0 74 06 56 FF D0 83 C4 04 8D 4E 10 51 E8", true };
    };

    /// Locations for WavePlacement.
    struct WavePlacement
    {
        /// @note A byte the size query tests (0xB7610) and the allocation clears (0xB7642).
        static constexpr Symbol Preset = { "WavePlacement::preset", 0x002F3A50, "", false };
        /// @note What the allocation returns (0xB764C).
        static constexpr Symbol Location = { "WavePlacement::location", 0x002F3A4C, "", false };
        /// @note What the size query returns while Preset is set (0xB7615).
        static constexpr Symbol Size = { "WavePlacement::size", 0x002F3A54, "", false };
    };

    /// Locations for SoundArena.
    struct SoundArena
    {
        /// @note Branches on the partition in ECX: zero for the resident, one for the level's, null for others (0xBA1C0).
        static constexpr Symbol Allocate = { "SoundArena::allocate", 0x000BA1C0, "83 E9 00 56 8B F2 74 2F 49 75 4A 8B 50 4C 8B 48 48 8D 4C 11 FF", true };
    };

    /// Locations for SoundOutput.
    struct SoundOutput
    {
        /// @note Reads the sound system and checks the mode in ECX for 1 and 2 before anything else (0x13EF11).
        static constexpr Symbol Configure = { "SoundOutput::configure", 0x0013EF10, "53 8B 1D ? ? ? ? 55 33 ED 3B CD 56 7E 5A 83 F9 02 7F 55 89 2D", true };
    };

}
