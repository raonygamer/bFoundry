#include <foundry/black/AreaTrigger.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/black/Equipment.hpp>
#include <foundry/black/Objective.hpp>
#include <foundry/black/PickupManager.hpp>
#include <foundry/black/ProjectilePool.hpp>
#include <foundry/black/PropAction.hpp>
#include <foundry/black/SceneEffects.hpp>
#include <foundry/black/ShadowList.hpp>
#include <foundry/black/Sky.hpp>
#include <foundry/black/Sparks.hpp>

#include <foundry/apt/AptCharacter.hpp>
#include <foundry/apt/AptValue.hpp>
#include <foundry/apt/UserFunctions.hpp>
#include <foundry/black/AI.hpp>
#include <foundry/black/ActorResources.hpp>
#include <foundry/black/Camera.hpp>
#include <foundry/black/CasingList.hpp>
#include <foundry/black/Character.hpp>
#include <foundry/black/CharacterModels.hpp>
#include <foundry/black/Collision.hpp>
#include <foundry/black/Container.hpp>
#include <foundry/black/DecalList.hpp>
#include <foundry/black/Display.hpp>
#include <foundry/black/Draw2D.hpp>
#include <foundry/black/DrawTexture.hpp>
#include <foundry/black/FrontEnd.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/black/Glass.hpp>
#include <foundry/black/LightVolume.hpp>
#include <foundry/black/MissionObjects.hpp>
#include <foundry/black/Muzzle.hpp>
#include <foundry/black/Particles.hpp>
#include <foundry/black/Physics.hpp>
#include <foundry/black/ProcessHeap.hpp>
#include <foundry/black/Profile.hpp>
#include <foundry/black/Random.hpp>
#include <foundry/black/RenderWareState.hpp>
#include <foundry/black/Sound.hpp>
#include <foundry/black/Weapon.hpp>

#include <array>

/// @file
/// Each symbol's place in the USA release, the code that shows a function is there in libhat's notation, and the
/// evidence for its name and signature.

namespace foundry::apt
{
    using black::Cdecl;
    using black::Stdcall;

    constinit GPointer<StringData>::Resolved EAString::s_EmptyInternalData = { "EAStringC::s_EmptyInternalData", 0x002AC7EC };
    /// @note Ret 0x14; holds an empty EAStringC (inc word [0x2AC7EC]) and reads the interpreter's
    ///       mpCurrentFunction at +0x30.
    constinit GFunction<bool(InRegister<bjit::guest::Register::EAX, GPointer<Value>>, InRegister<bjit::guest::Register::EDX, GPointer<const EAString>>, GPointer<ActionInterpreter>, GPointer<Value>, std::int32_t, std::int32_t, std::int32_t)>::Resolved ActionInterpreter::SetVariable = { "AptActionInterpreter::setVariable", Stdcall, { 0x00100DB0, "51 66 FF 05 ? ? ? ? 53 55 8B 6C 24 14 8B D8" } };
    /// @note Thiscall, ret 0x18.
    constinit GFunction<GPointer<Value>(InRegister<bjit::guest::Register::ECX, GPointer<ActionInterpreter>>, GPointer<Value>, GPointer<Value>, GPointer<const EAString>, std::int32_t, std::int32_t, std::int32_t)>::Resolved ActionInterpreter::GetVariable = { "AptActionInterpreter::getVariable", Stdcall, { 0x000F8A90, "83 EC 0C 66 FF 05 ? ? ? ? 53 55 56 89 4C 24 10 8B 4C 24 24" } };
    /// @note Takes a string from the free list at 0x2F4310, or allocates 0x10 bytes.
    constinit GFunction<GPointer<String>(GPointer<const char>)>::Resolved String::Create = { "AptString::Create", Cdecl, { 0x000F5600, "55 8B 6C 24 08 56 57 8B 3D ? ? ? ? 85 FF 0F 84" } };
    /// @note Stdcall, ret 4: the pool's action queue at +0x80.
    constinit GFunction<void(GPointer<AnimationPool>)>::Resolved AnimationPool::RunActions = { "AptAnimationPoolData::runActions", Stdcall, { 0x0010F180, "83 EC 08 8B 44 24 0C 53 56 8B B0 80 00 00 00 8B 5E 04 3B 5E 08" } };
    /// @note Starts the bounds from the empty ones at 0x295D10 and 0x296004.
    constinit GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<Bounds>>, InRegister<bjit::guest::Register::ECX, GPointer<CIH>>)>::Resolved CIH::MeasureBounds = { "AptCIH::measureBounds", Cdecl, { 0x000E9310, "F3 0F 10 05 ? ? ? ? F3 0F 10 0D ? ? ? ? 50 F3 0F 11 00" } };
}

namespace black
{
    namespace apt = foundry::apt;

    /// @note Read as the game by its loop (0x20F6E5) and its clock's users (0x17B314, 0x206180).
    constinit decltype(PadSampler::Current) PadSampler::Current = { "PadSampler::current", 0x002D45E8 };
    constinit decltype(Game::Current) Game::Current = { "Game::current", 0x002D45F0 };
    constinit GFunction<GPointer<Font>(GPointer<Game>, GPointer<const char>)>::Resolved Game::FontNamed = { "Game::fontNamed", Stdcall, { 0x00013CD0, "53 55 8B 6C 24 0C 56 8D 9D 7C 10 02 00 57 33 F6" } };
    /// @note Thiscall, in the state's table at 0x29528C; reads the game's clock at +0x20140 against End.
    constinit decltype(MissionEnding::Update) MissionEnding::Update = { "MissionEnding::update", Cdecl, { { 0x0020DF20 }, "83 EC 10 57 8B 3D ? ? ? ? F3 0F 10 87 40 01 02 00 0F 2F 41 08" } };
    /// @note ESI world, ECX unit. Returns AL and requests transition 2 at 0x1C7660.
    constinit decltype(World::ActivateNext) World::ActivateNext = { "World::activateNext", Cdecl, { { 0x001C7620 }, "39 8E F0 5A 00 00 74 03 32 C0 C3 8D 51 01 33 C0" } };
    /// @note ECX world, ret 4. Requests transition 1 at 0x1B73CD.
    constinit decltype(World::Advance) World::Advance = { "World::advance", Stdcall, { { 0x001B73B0 }, "8B 91 F4 5A 00 00 0F B6 52 11 8B 81 F0 5A 00 00" } };
    /// @note 0x1FBA2E–0x1FBA3C invalidate the owner's dictionary entries before resetting its arena.
    constinit decltype(LevelMemory::Instance) LevelMemory::Instance = { "LevelMemory::instance", 0x002D12E8 };
    constinit decltype(LevelMemory::Reset) LevelMemory::Reset = { "LevelMemory::reset", Stdcall, { 0x001F40A0, "55 8B 6C 24 0C 56 57 8B 3D ? ? ? ? BE 04 00 00 00" } };
    constinit decltype(Resources::ForgetArena) Resources::ForgetArena = { "Resources::forgetArena", Stdcall, { 0x001F82D0, "53 55 8B 6C 24 0C 56 57 8B F0 55 8D BE 90 0C 00 00 BB 0B 00 00" } };
    /// @note One group per bank at 0xE02ED. The corresponding 0xDC42C registers its single body.
    constinit decltype(PhysicsGroup::Construct) PhysicsGroup::Construct = { "PhysicsGroup::construct", Stdcall, { 0x000DEC60, "55 8B EC 83 E4 F0 83 EC 78 33 C0 53 8B 5D 08 66 89 46 0E" } };
    /// @note 0x1EB23B unlinks each sector via the intrusive world list. 0x1EDCAB waits for unload.
    constinit decltype(World::Unlink) World::Unlink = { "World::unlink", Cdecl, { 0x001BEB40, "8B 87 B4 5C 00 00 53 33 DB 33 C9 3B C3 56 74 2E 3B C2" } };
    constinit decltype(World::Unload) World::Unload = { "World::unload", Stdcall, { 0x001EBD60, "53 55 8B 6C 24 0C 8B 85 E4 5A 00 00 83 C0 E3 83 F8 04 56 57" } };
    constinit decltype(UnitGrass::Draw) UnitGrass::Draw = { "UnitGrass::draw", Cdecl, { 0x00177000, "55 56 8B F0 A1 ? ? ? ? 8B 88 68 D6 00 00 57" } };
    constinit decltype(UnitGrass::Collect) UnitGrass::Collect = { "UnitGrass::collect", Cdecl, { 0x001764B0, "83 EC 0C A1 ? ? ? ? F3 0F 10 86 70 04 00 00" } };
    constinit decltype(GrassField::Submit) GrassField::Submit = { "GrassField::submit", Cdecl, { 0x00173910, "55 8B EC 83 E4 F0 83 EC 68 8B 83 38 04 00 00" } };
    constinit decltype(GrassField::Brightness) GrassField::Brightness = { "GrassField::brightness", 0x002A8144 };

    constinit decltype(UnitSlot::ConstructProps) UnitSlot::ConstructProps = { "UnitSlot::constructProps", Stdcall, { 0x001D3610, "83 EC 10 53 55 8B 6C 24 1C 56 8B 75 30 33 DB 3B F3 57 89 5D 18" } };
    /// @note USA 0x1EB6B1 takes a stack pointer to the slot, ret 4 at 0x1EB7CE.
    constinit decltype(UnitSlot::Release) UnitSlot::Release = { "UnitSlot::release", Stdcall, { { 0x001EB6B0 }, "55 8B 6C 24 08 8B 45 00 83 F8 02 0F 8C" } };
    /// @note Called with the active unit's slot at 0x1F11BE and once a unit has loaded at 0x1EBC5C, ret 4 at 0x1EB6A5.
    constinit decltype(UnitSlot::Activate) UnitSlot::Activate = { "UnitSlot::activate", Stdcall, { { 0x001EB440 }, "55 8B 6C 24 08 83 7D 00 1C 0F 85 ? ? ? ? 8B 45 10" } };
    /// @note Called for both slots at 0x1EBB5D and 0x1EBB69, ret 4 at 0x1EB434.
    constinit decltype(UnitSlot::Deactivate) UnitSlot::Deactivate = { "UnitSlot::deactivate", Stdcall, { { 0x001EB1F0 }, "55 8B 6C 24 08 8A 45 38 84 C0 0F 84 ? ? ? ? A1" } };
    constinit decltype(UnitSlot::ResetScript) UnitSlot::ResetScript = { "UnitSlot::resetScript", Cdecl, { { 0x001B4EB0 }, "53 55 56 8B F0 8B 46 0C 57 33 DB 33 FF 3B C3 7E 13 8B 46 08" } };
    /// @note 0x1EB509 supplies the physics system, prop and zero, with ECX = -1 and EAX = 8.
    constinit decltype(UnitProp::RegisterPhysics) UnitProp::RegisterPhysics = { "UnitProp::registerPhysics", Stdcall, { { 0x000E0820 }, "55 8B EC 83 E4 F0 51 53 8B 5D 08 56 8B F1 83 FE FF 57" } };
    /// @note 0x1EB51F pushes the world. 0x1CE207 links EAX into its object list.
    constinit decltype(UnitProp::Attach) UnitProp::Attach = { "UnitProp::attach", Stdcall, { { 0x001CE1F0 }, "55 8B EC 83 E4 F0 83 EC 14 53 8B 5D 08 56 8B F0 8B 83" } };
    /// @note 0x1EB2AF and 0x1EB2EF unregister ESI from the world in EDI with the cleanup flag set.
    constinit decltype(UnitProp::Detach) UnitProp::Detach = { "UnitProp::detach", Stdcall, { { 0x001CE270 }, "8A 86 3B 01 00 00 84 C0 0F 84 A0 00 00 00 8B 15" } };
    /// @note The unit's props are made with it from the counts at 0x1C73C0, plain ret at 0x1D0111.
    constinit decltype(CompactProp::Construct) CompactProp::Construct = { "CompactProp::construct", Cdecl, { { 0x001CFF50 }, "55 8B EC 83 E4 F0 83 EC 28 56 57 8B C3 E8 ? ? ? ? 33 FF 3B D7" } };
    /// @note Set by the element constructor at 0x16112.
    constinit decltype(CompactProp::Methods) CompactProp::Methods = { "CompactProp::methods", 0x0028ECA8 };
    /// @note Takes the physics system's bodies for the unit's bank, read at 0x1D1A6F.
    constinit decltype(CompoundProp::Construct) CompoundProp::Construct = { "CompoundProp::construct", Stdcall, { { 0x001D1770 }, "55 8B EC 83 E4 F0 83 EC 28 53 57 8B C6 E8 ? ? ? ? 89 96 14 01 00 00" } };
    /// @note Set by the element constructor at 0x16122.
    constinit decltype(CompoundProp::Methods) CompoundProp::Methods = { "CompoundProp::methods", 0x0028ED98 };
    /// @note At 0x1FBD54 BLACK searches the textures at +0xC64 by string. Returns a resource or zero.
    constinit decltype(Resources::FindTexture) Resources::FindTexture = { "Resources::findTexture", Stdcall, { { 0x001FBCE0 }, "51 A1 ? ? ? ? 8B 88 E4 0D 00 00 53 55 56 8B 34 CD ? ? ? ? 57 E8 ? ? ? ? 8B 7C 24 18 8B 1D ? ? ? ? 3B C6" } };
    /// @note ESI holds the dictionary, 0x14B77 calls the model fixup for each entry.
    constinit decltype(ModelDictionary::RelocateModels) ModelDictionary::RelocateModels = { "ModelDictionary::relocateModels", Cdecl, { { 0x00014B50 }, "53 8B C6 E8 ? ? ? ? 8B 46 08 33 DB 85 C0 7E 28 55 57" } };
    /// @note Searches the eleven geometry dictionaries at +0xC90.
    constinit decltype(Resources::FindModel) Resources::FindModel = { "Resources::findModel", Stdcall, { { 0x001F83E0 }, "51 A1 ? ? ? ? 8B 88 E4 0D 00 00 53 55 56 8B 34 CD ? ? ? ? 57 E8 ? ? ? ? 8B 6C 24 20 8B 5C 24 1C 3B C6 8B 74 24 18 0F 94 44 24 13 33 FF 81 C6 90 0C 00 00" } };
    /// @note The character's ground probe calls it at 0x1DF6AA and tests AL.
    constinit decltype(WorldHit::Trace) WorldHit::Trace = { "WorldHit::trace", Stdcall, { { 0x001DAFF0 }, "55 8B EC 83 E4 F0 81 EC 84 00 00 00 0F 28 19 0F 28 10" } };
    /// @note EAX carries the package base, both dictionary pointers are rebased at 0xB5F32.
    constinit decltype(ModelBundle::Relocate) ModelBundle::Relocate = { "ModelBundle::relocate", Cdecl, { { 0x000B5F20 }, "53 56 57 8B F8 8B 0F 8B 57 04 03 CF 8B F1 03 D7" } };
    /// @note USA 0x1E1290 receives the manager in EAX, ret 12 at 0x1E1364.
    constinit decltype(LookController::Message) LookController::Message = { "LookController::message", Stdcall, { { 0x001D54C0 }, "83 7C 24 04 05 53 8B D9 0F 85 8F 00 00 00 8B 83" } };

    constinit decltype(LookController::ReadInput) LookController::ReadInput = { "LookController::readInput", Cdecl, { { 0x001EC450 }, "55 8B EC 83 E4 F0 83 EC 74 53 8B D9 8B 83 8C 00 00 00 56 8B B0 9C 02 00 00" } };
    constinit decltype(LookController::Enter) LookController::Enter = { "LookController::enter", Cdecl, { { 0x001BD360 }, "8B 81 8C 00 00 00 83 B8 84 03 00 00 02 75 25 A1" } };

    constinit decltype(DeathController::Update) DeathController::Update = { "DeathController::update", Cdecl, { { 0x001C6410 }, "A1 ? ? ? ? F3 0F 10 48 1C 83 EC 0C 56 8B F1 0F BE 86 C4 00" } };

    constinit decltype(GameState::Fail) GameState::Fail = { "GameState::fail", Stdcall, { { 0x001F45C0 }, "83 49 0C 01 C2 04 00 CC CC CC CC CC CC CC CC CC" } };

    constinit decltype(GameState::Complete) GameState::Complete = { "GameState::complete", Stdcall, { { 0x001F45B0 }, "83 49 0C 02 C2 04 00 CC CC CC CC CC CC CC CC CC" } };

    constinit decltype(Mission::Continue) Mission::Continue = { "Mission::continue", Cdecl, { { 0x001240D0 }, "56 8B 35 ? ? ? ? 57 6A 00 8D BE E7 38 00 00 6A 00 68 ? ? ? ? 8B C7" } };

    constinit decltype(CasingList::Draw) CasingList::Draw = { "CasingList::draw", Stdcall, { 0x00173650, "55 8B EC 83 E4 F0 81 EC F4 00 00 00 8B 4D 08 53 33 C0 56 33 F6 81 C1 B0 37 00 00" } };
    constinit decltype(SceneEffects::Draw) SceneEffects::Draw = { "SceneEffects::draw", Stdcall, { 0x00178C80, "51 53 8B 5C 24 0C 56 57 8D 83 A0 3E 05 00 E8 ? ? ? ? 8D BB 20 D0 02 00" } };
    constinit decltype(CameraBlur::Update) CameraBlur::Update = { "CameraBlur::update", Cdecl, { 0x00168A30, "55 8B EC 83 E4 F0 81 EC 80 00 00 00 0F 28 06 8B 0D ? ? ? ?" } };
    constinit decltype(CameraBlur::Draw) CameraBlur::Draw = { "CameraBlur::draw", Cdecl, { 0x00173C30, "55 8B EC 83 E4 F0 81 EC 44 02 00 00 53 56 57 8B F1 E8 ? ? ? ? F3 0F 10 05" } };
    constinit decltype(EffectQuad::Initialize) EffectQuad::Initialize = { "EffectQuad::initialize", Cdecl, { 0x00161D00, "55 8B EC 83 E4 F0 83 EC 20 0F 57 C9 F3 0F 10 15 ? ? ? ? F3 0F 10 05 ? ? ? ? F3 0F 11 4E 08" } };
    constinit decltype(EffectQuad::ReflectionName) EffectQuad::ReflectionName = { "EffectQuad::reflectionName", 0x0028FFE0 };
    constinit decltype(EffectQuad::Illuminated) EffectQuad::Illuminated = { "EffectQuad::illuminated", 0x002F3C44 };
    constinit decltype(EffectQuad::Draw) EffectQuad::Draw = { "EffectQuad::draw", Cdecl, { 0x0016B1E0, "55 8B EC 83 E4 F0 81 EC 38 01 00 00 A1 ? ? ? ? 53 57 8B B8 90 D5 00 00" } };
    constinit decltype(SceneEffects::Current) SceneEffects::Current = { "SceneEffects::current", 0x002D1990 };

    constinit decltype(SceneEffects::Neutral) SceneEffects::Neutral = { "SceneEffects::neutral", 0x002AD690 };

    /// @note The unit cleanup at 0x1EB368 stops the matching placement list's eight layers per effect.
    constinit decltype(UnitEffects::Detach) UnitEffects::Detach = { "UnitEffects::detach", Cdecl, { { 0x00163C70 }, "51 53 56 33 DB 57 32 C0 0F BE F0 39 14 F1 74 0B FE C0 3C 02 7C F2" } };

    constinit decltype(MissionScore::RecordKill) MissionScore::RecordKill = { "MissionScore::recordKill", Cdecl, { { 0x001FF640 }, "55 8B EC 83 E4 F0 83 EC 0C 8B 0D ? ? ? ? 8B 81 70 10 02 00 81 C1 A0 0F 02 00" } };

    constinit decltype(WeaponDatabase::NoiseWeapons) WeaponDatabase::NoiseWeapons = { "WeaponDatabase::noiseWeapons", 0x002D67F8 };

    constinit decltype(WeaponDatabase::NoiseClasses) WeaponDatabase::NoiseClasses = { "WeaponDatabase::noiseClasses", 0x002D680C };

    constinit decltype(Character::Submit) Character::Submit = { "Character::submit", Stdcall, { { 0x001C6150 }, "55 8B EC 83 E4 F0 51 53 56 57 8B F9 8B 87 20 03" } };

    constinit decltype(ProjectilePool::Current) ProjectilePool::Current = { "ProjectilePool::current", 0x002D1998 };

    constinit decltype(ProjectilePool::FireGrenade) ProjectilePool::FireGrenade = { "ProjectilePool::fireGrenade", Stdcall, { { 0x001DCE60 }, "55 8B EC 83 E4 F0 83 EC 18 53 8B 5D 10 56 32 C0" } };

    constinit decltype(ProjectilePool::ThrowGrenade) ProjectilePool::ThrowGrenade = { "ProjectilePool::throwGrenade", Stdcall, { { 0x001DD000 }, "55 8B EC 83 E4 F0 83 EC 18 53 8A 5D 14 56 32 C0" } };

    constinit decltype(ProjectilePool::FireRocket) ProjectilePool::FireRocket = { "ProjectilePool::fireRocket", Stdcall, { { 0x001E35F0 }, "32 C0 53 0F BE D0 8A 9C 0A 20 37 00 00 84 DB 74" } };

    constinit decltype(ProjectilePool::DetonateGrenade) ProjectilePool::DetonateGrenade = { "ProjectilePool::detonateGrenade", Stdcall, { { 0x001E3680 }, "83 EC 08 53 55 8B 6C 24 14 56 8D 88 00 37 00 00" } };

    constinit decltype(ProjectilePool::RemoveRocket) ProjectilePool::RemoveRocket = { "ProjectilePool::removeRocket", Stdcall, { { 0x001E34C0 }, "83 EC 08 53 55 8B 6C 24 14 8D 88 20 37 00 00 8D 98 80" } };

    constinit decltype(Projectile::UpdateGrenade) Projectile::UpdateGrenade = { "Projectile::updateGrenade", Stdcall, { { 0x001E4A30 }, "55 8B EC 83 E4 F0 83 EC 1C 56 8B F1 8A 86 17 01 00 00 84 C0 75 09 8B 45" } };
    constinit decltype(Projectile::UpdateRocket) Projectile::UpdateRocket = { "Projectile::updateRocket", Stdcall, { { 0x001E43F0 }, "F6 05 ? ? ? ? 01 53 56 57 8B F9 75 22 A1 ? ? ? ? 0F 57 C0" } };
    constinit decltype(Projectile::LaunchRocket) Projectile::LaunchRocket = { "Projectile::launchRocket", Cdecl, { { 0x001DDA70 }, "55 8B EC 83 E4 F0 83 EC 7C 84 DB 57 8B F8 0F 28" } };

    constinit decltype(Character::Strike) Character::Strike = { "Character::strike", Stdcall, { { 0x001DFA90 }, "55 8B EC 83 E4 F0 83 EC 24 53 56 57 8B F9 8B 87 9C" } };

    constinit decltype(Character::QueueBlast) Character::QueueBlast = { "Character::queueBlast", Stdcall, { { 0x001CD310 }, "8B 44 24 1C 8B 54 24 18 53 8B 5C 24 14 56 57 50 8B 44 24 24 52 8B 54 24 20 50 8D B1 E0 01" } };

    constinit decltype(Character::Blast) Character::Blast = { "Character::blast", Stdcall, { { 0x001DF830 }, "55 8B EC 83 E4 F0 83 EC 24 53 56 8B 75 1C 57 8B" } };

    constinit decltype(Character::Impact) Character::Impact = { "Character::impact", Stdcall, { { 0x001DFC30 }, "55 8B EC 83 E4 F0 83 EC 14 53 8B 5D 14 8B 83 B4" } };

    constinit decltype(Character::PlayerImpact) Character::PlayerImpact = { "Character::playerImpact", Stdcall, { { 0x001ED700 }, "55 8B EC 83 E4 F0 83 EC 38 56 57 8B F9 8B 87 84 03 00 00 85 C0" } };

    constinit decltype(Character::Crush) Character::Crush = { "Character::crush", Stdcall, { { 0x001D6000 }, "F3 0F 10 05 ? ? ? ? 0F 2F 44 24 04 77 6F 8B 82 84 03 00 00 85 C0 75 65 8B 82 24 03 00 00" } };

    constinit decltype(CompactProp::Damage) CompactProp::Damage = { "CompactProp::damage", Stdcall, { { 0x001E8C50 }, "83 EC 08 8B 86 A4 01 00 00 83 F8 FF 89 44 24 04" } };

    constinit decltype(CompoundProp::Damage) CompoundProp::Damage = { "CompoundProp::damage", Stdcall, { { 0x001E5070 }, "83 EC 14 53 8B 5C 24 1C 56 8B F0 8B 8E A0 01 00" } };

    constinit decltype(PropAction::Methods) PropAction::Methods = { "PropAction::methods", 0x0028EF58 };

    constinit decltype(PropAction::Trigger) PropAction::Trigger = { "PropAction::trigger", Stdcall, { { 0x001B4CC0 }, "56 57 8B F9 8B 47 20 8A 48 04 33 F6 84 C9 76 1C 8B 4F 24 0F BE 40 08 8B 0C B1 8B 11 50 FF 52 5C" } };

    constinit decltype(AreaTrigger::Methods) AreaTrigger::Methods = { "AreaTrigger::methods", 0x0028EF88 };

    constinit decltype(SceneAction::Type31) SceneAction::Type31 = { "SceneAction::type31", 0x0028F0E0 };

    constinit decltype(SceneAction::Type32) SceneAction::Type32 = { "SceneAction::type32", 0x0028F0A4 };

    constinit decltype(AreaTrigger::Unit) AreaTrigger::Unit = { "AreaTrigger::unit", Stdcall, { { 0x001C1260 }, "8B 48 0C 8B 50 08 83 EC 14 57 51 52 8D 7C 24 10 E8 ? ? ? ? 8A 4C 24 1B 83 C4 08 80 F9 20" } };

    constinit decltype(AreaTrigger::Crosses) AreaTrigger::Crosses = { "AreaTrigger::crosses", Stdcall, { { 0x001C9270 }, "55 8B EC 83 E4 F0 83 EC 68 8B 0D ? ? ? ? 0F 28 0B 0F 28 81 C0 01 00 00" } };

    constinit decltype(AreaTrigger::Test) AreaTrigger::Test = { "AreaTrigger::test", Stdcall, { { 0x001C9370 }, "53 8B 5C 24 08 56 8B F1 8B C6 E8 F1 FE FF FF 84 C0" } };

    constinit decltype(Game::ResumeStreaming) Game::ResumeStreaming = { "Game::resumeStreaming", Stdcall, { { 0x001BE8F0 }, "A1 ? ? ? ? 8A 88 C9 10 02 00 84 C9 74 0A C7 80 8C 10 02 00 02 00 00 00 C3" } };

    constinit decltype(WeaponRig::SelectDetail) WeaponRig::SelectDetail = { "WeaponRig::selectDetail", Cdecl, { { 0x0017DA70 }, "6A 01 E8 ? ? ? ? 8A 86 B6 00 00 00 33 C9 83 C4 04 3A C1" } };
    constinit decltype(WeaponRig::UpdateAttachments) WeaponRig::UpdateAttachments = { "WeaponRig::updateAttachments", Stdcall, { { 0x0017F0A0 }, "55 8B EC 83 E4 F0 81 EC 74 01 00 00 53 8B 5D 08 56 57 83 C3 30" } };
    constinit decltype(WeaponRig::Request) WeaponRig::Request = { "WeaponRig::request", Cdecl, { { 0x0017F270 }, "83 EC 10 56 8B F1 8B 4E 54 C6 44 24 04 00 8B 51" } };

    constinit decltype(AIManager::ReportShot) AIManager::ReportShot = { "AIManager::reportShot", Stdcall, { { 0x001A22B0 }, "55 8B EC 83 E4 F0 83 EC 08 83 F8 0B 53 56 74 6C" } };

    constinit decltype(Glass::Draw) Glass::Draw = { "Glass::draw", Cdecl, { 0x0016FD60, "56 57 8B F8 E8 ? ? ? ? 32 C0 E8 ? ? ? ? 8D B7 04 16 01 00 6A 00 8B C6" } };
    constinit decltype(LightVolume::Draw) LightVolume::Draw = { "LightVolume::draw", Cdecl, { 0x00178C20, "56 8B C7 E8 ? ? ? ? 8B 35 ? ? ? ? 81 C6 B4 CA 00 00 E8 ? ? ? ? E8" } };
    constinit decltype(Tracers::Initialize) Tracers::Initialize = { "Tracers::initialize", Cdecl, { 0x00165890, "F6 05 ? ? ? ? 01 75 40 F3 0F 10 05 ? ? ? ? A1 ? ? ? ? F3 0F 11 05" } };
    constinit decltype(Tracers::Primary) Tracers::Primary = { "Tracers::primary", 0x00290008 };
    constinit decltype(Tracers::Secondary) Tracers::Secondary = { "Tracers::secondary", 0x0028FFFC };
    constinit decltype(Tracers::Laser) Tracers::Laser = { "Tracers::laser", 0x0028FFF0 };
    constinit decltype(Tracers::Build) Tracers::Build = { "Tracers::build", Stdcall, { 0x00165450, "55 8B EC 83 E4 F0 83 EC 68 53 8B 5D 08 56 8B F0 A1 ? ? ? ? A8 01 75 38" } };
    constinit decltype(Tracers::Advance) Tracers::Advance = { "Tracers::advance", Cdecl, { 0x00159AA0, "8A 15 ? ? ? ? 0F 57 C0 B9 01 00 00 00 84 D1 56 75 26 8B 15" } };
    constinit decltype(Tracers::Draw) Tracers::Draw = { "Tracers::draw", Cdecl, { 0x0016AF90, "A1 ? ? ? ? 8B 88 90 D5 00 00 57 51 E8 ? ? ? ? A1 ? ? ? ? 33 FF 83 C4 04 3B C7" } };
    constinit decltype(Tracers::Add) Tracers::Add = { "Tracers::add", Stdcall, { { 0x00168E20 }, "55 8B EC 83 E4 F0 83 EC 08 84 DB 56 57 0F 85 96" } };

    constinit decltype(FireEffects::Emit) FireEffects::Emit = { "FireEffects::emit", Stdcall, { { 0x00169960 }, "55 8B EC 83 E4 F0 83 EC 78 8B 4D 0C 8B 55 08 8B" } };

    constinit decltype(WeaponSound::Bind) WeaponSound::Bind = { "WeaponSound::bind", Stdcall, { { 0x001457C0 }, "8B 4C 24 10 8B 54 24 0C 55 8B 6C 24 08 57 50 8B" } };

    constinit decltype(Mission::Quit) Mission::Quit = { "Mission::quit", Cdecl, { { 0x00124850 }, "8B 0D ? ? ? ? 56 57 BA 01 00 00 00 E8 ? ? ? ? BE ? ? ? ? E8 ? ? ? ? 8B 35" } };

    constinit decltype(Mission::QuitFailed) Mission::QuitFailed = { "Mission::quitFailed", Cdecl, { { 0x00124750 }, "8B 0D ? ? ? ? 56 57 BA 01 00 00 00 E8 ? ? ? ? 8B 35 ? ? ? ? 6A 00 8D BE E7 38 00 00" } };

    constinit decltype(AIBrain::Construct) AIBrain::Construct = { "AIBrain::construct", Cdecl, { { 0x000145A0 }, "56 8B F1 C7 06 ? ? ? ? C7 86 D0 02 00 00 ? ? ? ? C7 86 A0 03 00 00" } };

    constinit decltype(AIBrain::Initialize) AIBrain::Initialize = { "AIBrain::initialize", Stdcall, { { 0x001C4550 }, "53 55 8B 6C 24 0C 56 57 8D B5 D0 0E 00 00 8B C5" } };

    constinit decltype(Objective::Advance) Objective::Advance = { "Objective::advance", Cdecl, { { 0x001BA430 }, "83 EC 10 57 8B F8 8B 46 08 85 C0 0F 84 3A 01 00" } };

    constinit decltype(ObjectiveAction::Trigger) ObjectiveAction::Trigger = { "ObjectiveAction::trigger", Stdcall, { { 0x001C2290 }, "8B 41 20 0F BE 50 0C 83 EA 00 74 24 4A 75 3D 8B" } };

    constinit decltype(MissionScore::Current) MissionScore::Current = { "MissionScore::current", 0x002D12CC };

    /// @note USA indexed by the reserve number at 0x1B56C9.
    constinit decltype(Inventory::Limits) Inventory::Limits = { "Inventory::limits", 0x00288D04 };
    /// @note USA ECX carries the inventory, EAX the reserve, ret 4 at 0x1B56E0.
    constinit decltype(Inventory::AddAmmo) Inventory::AddAmmo = { "Inventory::addAmmo", Stdcall, { { 0x001B56C0 }, "66 8B 54 24 04 66 01 14 41 66 8B 14 45 ? ? ? ? 56 66 8B 34 41" } };
    /// @note mov ax, [esi+edx*2]; movzx cx, cl; cmp ax, cx. USA ret at 0x1B57B8.
    constinit decltype(Inventory::TakeAmmo) Inventory::TakeAmmo = { "Inventory::takeAmmo", Cdecl, { { 0x001B57A0 }, "66 8B 04 56 66 0F B6 C9 66 3B C1 73 03 32 C0 C3 2B C1 66 89 04 56" } };
    /// @note Ten words from the table at 0x288CF0, then a byte for each weapon at [ecx+0x14]. USA ret at 0x1B5837.
    constinit decltype(Inventory::ResetAmmo) Inventory::ResetAmmo = { "Inventory::resetAmmo", Cdecl, { { 0x001B57F0 }, "56 BA ? ? ? ? 8B C1 2B D1 BE 0A 00 00 00 57 66 8B 3C 02 66 89 38" } };
    /// @note USA EDI carries the inventory, ret 4 at 0x1C9EF9.
    constinit decltype(Inventory::BeginTake) Inventory::BeginTake = { "Inventory::beginTake", Stdcall, { { 0x001C9DD0 }, "8B 0D ? ? ? ? 8B 81 48 58 00 00 85 C0 53 74 34 0F B6 80 48 01 00 00" } };

    constinit decltype(Pickup::Update) Pickup::Update = { "Pickup::update", Stdcall, { { 0x001E4580 }, "55 8B EC 83 E4 F0 83 EC 08 8B 45 08 56 57 50 8B" } };

    constinit decltype(PickupManager::Remove) PickupManager::Remove = { "PickupManager::remove", Stdcall, { { 0x001BED90 }, "F6 86 52 01 00 00 08 74 0B A1 ? ? ? ? 8B 48 0C 51 EB 41" } };

    /// @note USA EAX is the manager, ret 0x14 at 0x1E1095.
    constinit decltype(PickupManager::DropWeapon) PickupManager::DropWeapon = { "PickupManager::dropWeapon", Stdcall, { { 0x001E0EB0 }, "55 8B EC 83 E4 F0 83 EC 14 53 8A 5D 08 56 57 8B F8" } };

    constinit decltype(Pickup::Refresh) Pickup::Refresh = { "Pickup::refresh", Stdcall, { { 0x001CE1A0 }, "55 8B EC 83 E4 F0 83 EC 28 56 8B F0 0F 28 46 60 57 8D 44 24 10 50" } };

    constinit decltype(PickupManager::Drop) PickupManager::Drop = { "PickupManager::drop", Stdcall, { { 0x001E10D0 }, "83 EC 08 53 55 56 57 8B 3D ? ? ? ? 8B F0 B8 02 00 00 00 8B CF C7 44 24 14 00 00 00 00 E8 ? ? ? ?" } };

    constinit decltype(PickupManager::Spawn) PickupManager::Spawn = { "PickupManager::spawn", Stdcall, { { 0x001E1290 }, "55 56 57 8B F0 33 ED E8 ? ? ? ? 8B F8 85 FF" } };
    /// @note Gameplay pickup manager used by the mission object loader.
    constinit decltype(PickupManager::Current) PickupManager::Current = { "PickupManager::current", 0x002D0D64 };
    /// @note 0x1EE6A6 passes the manager in ECX. The return at 0x1B762C sets AL to one.
    constinit decltype(PickupManager::Reset) PickupManager::Reset = { "PickupManager::reset", Cdecl, { 0x001B75D0, "53 33 DB 56 89 99 48 58 00 00 88 99 50 58 00 00 8D 91" } };
    /// @note 0x1EBBF3 passes the manager in EAX. Only linked pickups leave the spatial index.
    constinit decltype(PickupManager::Clear) PickupManager::Clear = { "PickupManager::clear", Cdecl, { 0x001CE470, "53 55 56 8B F0 57 8D AE 04 58 00 00 BB 40 00 00 00 80" } };
    /// @note 0x20C43B passes the manager in EAX for virtual method +0x44 on all 64 objects.
    constinit decltype(PickupManager::Initialize) PickupManager::Initialize = { "PickupManager::initialize", Cdecl, { 0x001B7630, "53 56 8B F0 57 C6 86 50 58 00 00 00 8D BE 04 58 00 00" } };
    /// @note The title's frame loads it into EAX for the manager's update at 0x20F781, 0x20F7CF and 0x20F80E.
    constinit decltype(ProfileManager::Current) ProfileManager::Current = { "ProfileManager::current", 0x002D19BC };
    /// @note EAX file, no stack arguments, plain ret at 0x1F2E4D.
    constinit decltype(ProfileManager::Sign) ProfileManager::Sign = { "ProfileManager::sign", Cdecl, { { 0x001F2E20 }, "56 57 6A 01 8B F8 E8 ? ? ? ? 8B F0 83 FE FF 74 19 68 EC 17 00 00" } };
    /// @note EAX file, no stack arguments, sete al then ret at 0x1F2E10.
    constinit decltype(ProfileManager::Verify) ProfileManager::Verify = { "ProfileManager::verify", Cdecl, { { 0x001F2DC0 }, "83 EC 14 56 57 6A 01 8B F8 E8 ? ? ? ? 8B F0 83 FE FF 74 17 68 EC 17 00 00" } };
    /// @note Read as the world by the loader's wait at 0x1F9130.
    constinit decltype(World::Current) World::Current = { "World::current", 0x002D45D4 };
    /// @note Read by the CRT heap accessor at 0x26FE9.
    constinit decltype(ProcessHeap::Current) ProcessHeap::Current = { "ProcessHeap::current", 0x00566154 };
    /// @note The clock's update at 0xBE3F0: cmp against [frame] at 0xBE3F3, movss xmm0, [RetailStep] at 0xBE45B.
    constinit GPointer<std::uint32_t>::Resolved GameTimer::Frame = { "GameTimer::frame", 0x002F4368 };
    constinit GPointer<float>::Resolved GameTimer::RetailStep = { "GameTimer::retailStep", 0x002F3A38 };
    constinit GPointer<Random>::Resolved Random::Particles = { "Random::particles", 0x002D9530 };
    constinit GPointer<Random>::Resolved Random::Weapons = { "Random::weapons", 0x002D6840 };
    constinit decltype(PhysicsAssembly::Construct) PhysicsAssembly::Construct = { "PhysicsAssembly::construct", Cdecl, { 0x0007BC40, "83 EC 08 8B 4C 24 10 8B 44 24 0C 51 8D 54" } };
    constinit decltype(PhysicsAssembly::Wake) PhysicsAssembly::Wake = { "PhysicsAssembly::wake", Cdecl, { 0x0007BF20, "55 57 8B F9 8B 47 08 33 ED 85 C0 76 3E 53" } };
    /// @note 0x75657 passes the world in ECX. The walker calls 0x785F0 for active links from the sentinel at +0x340.
    constinit decltype(PhysicsWorld::PrepareJoints) PhysicsWorld::PrepareJoints = { "PhysicsWorld::prepareJoints", Cdecl, { { 0x00077560 }, "57 8B F9 8B 4F 50 33 C0 3B C8 89 47 3C 89 47 38 74 44 53 8B 5F 10 55 8D AF 40 03 00 00" } };
    /// @note 0x75650 passes the world in ECX. The loop visits +0x30 contacts at +0x0C in 0x100-byte steps.
    constinit decltype(PhysicsWorld::PrepareContacts) PhysicsWorld::PrepareContacts = { "PhysicsWorld::prepareContacts", Cdecl, { { 0x000775C0 }, "53 56 57 8B F9 8B 47 30 8B 5F 0C 33 F6 85 C0 76 15 8B CB E8 08 3A 00 00 8B 47 30 46 81 C3 00 01 00 00" } };
    /// @note 0x75698 passes the world in ECX. Its list walker calls 0x77910 once per body until +0x270.
    constinit decltype(PhysicsWorld::Integrate) PhysicsWorld::Integrate = { "PhysicsWorld::integrate", Cdecl, { { 0x00076860 }, "56 8B B1 9C 02 00 00 57 8D B9 70 02 00 00 8B FF 8B CE E8 99 10 00 00 8B 76 2C 3B F7 75 F2 5F 5E C3" } };
    /// @note The dispatcher at 0x7565C passes the world in ECX to one of three loops, all returning at 0x75696.
    constinit decltype(PhysicsWorld::SolveContacts) PhysicsWorld::SolveContacts = { "PhysicsWorld::solveContacts", Cdecl, { { 0x00076890 }, "55 8B EC 83 EC 14 8B 41 0C 8B 51 08 89 45 EC 8B 41 30 8B 89 98 03 00 00" } };
    constinit decltype(PhysicsWorld::SolveJoints) PhysicsWorld::SolveJoints = { "PhysicsWorld::solveJoints", Cdecl, { { 0x00076BD0 }, "55 8B EC 83 EC 14 8B 41 10 8B 51 08 89 45 EC 8B 41 38 8B 89 98 03 00 00" } };
    constinit decltype(PhysicsWorld::SolveCombined) PhysicsWorld::SolveCombined = { "PhysicsWorld::solveCombined", Cdecl, { { 0x00076F20 }, "55 8B EC 83 EC 1C 8B 41 0C 8B 51 10 89 45 E4 8B 41 08 89 55 F0 8B 51 30 89 45 EC 8B 41 38 8B 89 98 03 00 00" } };
    /// @note 0xDF6F7–0xDF857 measure, initialize and link both allocations in order. All four
    ///       queries and constructors take an output pointer followed by the limits and return the base.
    constinit decltype(PhysicsLimits::Defaults) PhysicsLimits::Defaults = { "PhysicsLimits::defaults", 0x00562F40 };
    constinit decltype(PhysicsSolver::MeasureSolver) PhysicsSolver::MeasureSolver = { "PhysicsSolver::measureSolver", Cdecl, { 0x0007CFC0, "83 EC 30 8D 44 24 18 50 8B 44 24 3C E8 ? ? ? ? 8B 08" } };
    constinit decltype(PhysicsSolver::MeasurePairs) PhysicsSolver::MeasurePairs = { "PhysicsSolver::measurePairs", Cdecl, { 0x0007DB70, "83 EC 28 8B 44 24 30 57 8D 7C 24 18 E8 ? ? ? ? 8B 08" } };
    constinit decltype(PhysicsSolver::Construct) PhysicsSolver::Construct = { "PhysicsSolver::construct", Cdecl, { 0x0007D010, "83 EC 38 53 55 56 57 8B 7C 24 50 8D 44 24 30 50 8B C7" } };
    constinit decltype(PhysicsSolver::ConstructPairs) PhysicsSolver::ConstructPairs = { "PhysicsSolver::constructPairs", Cdecl, { 0x0007DBC0, "83 EC 30 53 8B 5C 24 3C 55 56 57 8B C3 8D 7C 24 2C" } };
    constinit decltype(PhysicsSolver::BindPairs) PhysicsSolver::BindPairs = { "PhysicsSolver::bindPairs", Stdcall, { 0x0007C130, "83 EC 08 56 8B F1 8B 4E 1C 85 C9 57 8B 7C 24 14 89 7E 14" } };
    constinit decltype(PhysicsSolver::Attach) PhysicsSolver::Attach = { "PhysicsSolver::attach", Stdcall, { 0x0007C530, "83 EC 1C 53 8B 5C 24 24 8B 43 08 55 56 8B" } };
    constinit decltype(PhysicsSolver::Detach) PhysicsSolver::Detach = { "PhysicsSolver::detach", Stdcall, { 0x0007D580, "83 EC 08 8B 44 24 0C 53 55 56 57 8B 38 8B" } };
    constinit decltype(ShapeMethods::Box) ShapeMethods::Box = { "ShapeMethods::box", 0x0029811C };
    /// @note 0xDD371 resets the 166 owners. Both removal paths clear the same owner and unlink the collider.
    constinit decltype(PhysicsSystem::BodyOwners) PhysicsSystem::BodyOwners = { "PhysicsSystem::bodyOwners", 0x002ED418 };
    constinit decltype(PhysicsSystem::BeginMission) PhysicsSystem::BeginMission = { "PhysicsSystem::beginMission", Cdecl, { 0x000DD2E0, "55 8B EC 83 E4 F0 83 EC 0C A1 ? ? ? ? F3 0F 10 80 3C 01 02 00 8B 0E" } };
    constinit decltype(PhysicsSystem::RegisterCharacter) PhysicsSystem::RegisterCharacter = { "PhysicsSystem::registerCharacter", Stdcall, { 0x000DF400, "55 8B EC 83 E4 F0 83 EC 08 56 57 33 C0 8D 49 00 8A 8C 03 60 29 00 00" } };
    constinit decltype(PhysicsSystem::FindCollider) PhysicsSystem::FindCollider = { "PhysicsSystem::findCollider", Cdecl, { 0x000DBA70, "56 8B F1 8B 08 E8 ? ? ? ? 2B 30 B8 E9 A2 8B 2E F7 EE" } };
    constinit decltype(PhysicsSystem::RemoveProp) PhysicsSystem::RemoveProp = { "PhysicsSystem::removeProp", Stdcall, { 0x000DBB60, "55 8B 6C 24 08 57 33 FF 8D 43 50 EB 03 8D 49 00" } };
    constinit decltype(PhysicsSystem::RemoveCharacter) PhysicsSystem::RemoveCharacter = { "PhysicsSystem::removeCharacter", Stdcall, { 0x000DBBE0, "55 8B 6C 24 08 57 33 FF 8D 83 20 23 00 00 8B FF" } };
    constinit decltype(PhysicsSystem::Current) PhysicsSystem::Current = { "PhysicsSystem::current", 0x002D45F4 };

    constinit decltype(DecalList::Initialize) DecalList::Initialize = { "DecalList::initialize", Cdecl, { 0x00164850, "55 8B EC 83 E4 F0 83 EC 18 F3 0F 10 05 ? ? ? ? 56 F3 0F 11 44 24 0C" } };
    constinit decltype(DecalList::TextureName) DecalList::TextureName = { "DecalList::textureName", 0x0028FFD4 };
    constinit decltype(DecalList::Atlas) DecalList::Atlas = { "DecalList::atlas", 0x002D80E0 };
    constinit decltype(DecalList::Begin) DecalList::Begin = { "DecalList::begin", Cdecl, { 0x0015AC90, "55 8B EC 83 E4 F8 83 EC 0C A1 ? ? ? ? 85 C0 F3 0F 10 05 ? ? ? ? 56" } };
    constinit decltype(DecalList::World) DecalList::World = { "DecalList::world", Cdecl, { 0x0016C510, "53 56 8B F7 BB 08 00 00 00 8D A4 24 00 00 00 00 8A 46 0D 84 C0 74 1C 66" } };
    constinit decltype(DecalList::Props) DecalList::Props = { "DecalList::props", Cdecl, { 0x0016C4C0, "53 56 8D B7 88 00 00 00 BB 0C 00 00 00 8D 49 00 8A 46 05 84 C0" } };
    constinit decltype(DecalList::Parts) DecalList::Parts = { "DecalList::parts", Cdecl, { 0x0016C440, "53 55 56 8D B7 48 01 00 00 BB 08 00 00 00 8B FF 8A 46 05 84 C0" } };
    constinit decltype(ShadowList::Draw) ShadowList::Draw = { "ShadowList::draw", Stdcall, { 0x001700B0, "55 8B EC 83 E4 F0 81 EC 44 01 00 00 A1 ? ? ? ? 8B 88 90 D5 00 00 53 56 57 51" } };
    constinit decltype(ShadowList::Visit) ShadowList::Visit = { "ShadowList::visit", Cdecl, { 0x0016C5E0, "55 8B EC 83 E4 F0 81 EC E8 00 00 00 8B 45 08 F3 0F 10 05 ? ? ? ? 0F 2F 40 14" } };
    constinit decltype(ShadowList::Query) ShadowList::Query = { "ShadowList::query", Stdcall, { 0x000D2260, "55 8B EC 83 E4 F0 81 EC 54 02 00 00 53 8B 5D 08 56 8B 75 0C 57 8B C6 8B CB" } };
    constinit decltype(ShadowList::TextureName) ShadowList::TextureName = { "ShadowList::textureName", 0x00290028 };
    constinit decltype(Sky::Initialize) Sky::Initialize = { "Sky::initialize", Cdecl, { 0x00173B80, "56 33 F6 68 C0 41 00 00 89 35 ? ? ? ? 89 35 ? ? ? ? 89 35" } };
    constinit decltype(Sky::Prepare) Sky::Prepare = { "Sky::prepare", Cdecl, { 0x001EC010, "55 8B EC 83 E4 F0 81 EC D8 01 00 00 F3 0F 10 05 ? ? ? ? F3 0F 11 44" } };
    constinit decltype(Sky::Draw) Sky::Draw = { "Sky::draw", Cdecl, { 0x001EB080, "55 8B EC 83 E4 F0 83 EC 1C F3 0F 10 50 04 F3 0F 10 18 F3 0F 10 05" } };
    constinit decltype(Sky::Gradient) Sky::Gradient = { "Sky::gradient", 0x002D9EB4 };
    constinit decltype(Sky::Clouds) Sky::Clouds = { "Sky::clouds", 0x002D9EB8 };
    constinit decltype(Sky::Overcast) Sky::Overcast = { "Sky::overcast", 0x002D80DC };
    constinit decltype(Sky::Planar) Sky::Planar = { "Sky::planar", 0x00565624 };
    constinit decltype(ParticleQueues::Draw) ParticleQueues::Draw = { "ParticleQueues::draw", Cdecl, { 0x00175B80, "55 8B EC 83 E4 F0 81 EC 74 01 00 00 A1 ? ? ? ? 53 56 57 50 8D 44 24 34" } };
    constinit decltype(ParticleQueues::Time) ParticleQueues::Time = { "ParticleQueues::time", 0x002D80E4 };
    constinit decltype(ParticleQueues::Current) ParticleQueues::Current = { "ParticleQueues::current", 0x002D9540 };
    constinit decltype(SparkSystem::Draw) SparkSystem::Draw = { "SparkSystem::draw", Cdecl, { 0x0016FC40, "56 6A 00 33 C9 E8 ? ? ? ? 33 F6 83 C4 04 66 39 B7 0C 60 00 00" } };
    constinit decltype(FogSettings::Current) FogSettings::Current = { "FogSettings::current", 0x002D19C0 };
    constinit decltype(ScreenTint::Draw) ScreenTint::Draw = { "ScreenTint::draw", Stdcall, { 0x0016FF20, "55 8B EC 83 E4 F0 83 EC 34 A1 ? ? ? ? 0F 28 40 50 53 8B 5D 08 56" } };
    constinit decltype(FogSettings::Apply) FogSettings::Apply = { "FogSettings::apply", Stdcall, { 0x0016FAB0, "55 8B EC 83 E4 F0 83 EC 1C F3 0F 10 43 10 D9 07" } };
    constinit decltype(Display::BeginFrame) Display::BeginFrame = { "Display::beginFrame", Cdecl, { 0x001762B0, "55 8B EC 83 E4 F0 83 EC 24 53 56 57 8B F1 E8" } };
    constinit decltype(Display::SelectCamera) Display::SelectCamera = { "Display::selectCamera", Cdecl, { 0x00170580, "F3 0F 10 05 ? ? ? ? F3 0F 10 0D ? ? ? ? F3 0F 58 C8" } };
    constinit decltype(Display::LightingGain) Display::LightingGain = { "Display::lightingGain", 0x0055CB00 };
    constinit decltype(Display::Current) Display::Current = { "Display::current", 0x002D67F4 };
    constinit GPointer<const GammaRamp>::Resolved Display::ActiveGammaRamp = { "Display::gammaRamp", 0x002D68D8 };
    /// @note 0xEE0 into the device's state at 0x279B50.
    constinit GPointer<Viewport>::Resolved Display::ActiveViewport = { "Display::viewport", 0x0027AA30 };
    constinit GPointer<float>::Resolved Display::StageInset = { "Display::stageInset", 0x00295DA4 };
    /// @note SetGammaLevel, the picture setup's native, stores the level here, over 100 in the game's options and
    ///       in the display.
    constinit GPointer<std::int32_t>::Resolved PictureSetup::Brightness = { "PictureSetup::brightness", 0x002F417C };
    constinit GPointer<std::uint32_t>::Resolved Language::Current = { "Language::current", 0x002D0D78 };
    constinit GPointer<const std::uint8_t>::Resolved Mission::Levels = { "Mission::levels", 0x00288648 };
    /// @note Sets the loader's state as the next (0x2D0D68), the level's film by the level (Game + 0x2042C,
    ///       0x20DE2E) and asks the front end for "FMVPlayer" (0x20DE7F).
    constinit GFunction<void(GPointer<const char>)>::Resolved Mission::StartNew = { "Mission::startNew", Cdecl, { 0x0020DE00, "8B 0D ? ? ? ? 8D 81 78 0F 02 00 A3 ? ? ? ? 0F B6 81 0C 02 02 00" } };
    /// @note Destructs the front end's movie (0x1241A3), loads Empty (0x1241F2), enters the mission's state
    ///       (0x12421F) and sets stage 1 (0x12422B).
    constinit GFunction<void(GPointer<const char>)>::Resolved Mission::Restart = { "Mission::restart", Cdecl, { 0x00124190, "53 56 8B 35 ? ? ? ? 57 33 DB 53 8D BE E7 38 00 00" } };
    constinit GPointer<std::uint32_t>::Resolved Input::Map = { "Input::map", 0x002F3BD4 };
    constinit GPointer<std::uint32_t>::Resolved Language::SpeechSuffixes = { "Language::speechSuffixes", 0x002AB3D4 };

    /// @note Updated at 0x20F0DE; each state's render draws it from here (0x20B91B to 0x20BC0A).
    constinit decltype(FrontEnd::Current) FrontEnd::Current = { "FrontEnd::current", 0x002D199C };
    /// @note USA 0x20EE23 selects N or P and 0x20EE38 looks up the second filename argument.
    constinit decltype(FrontEnd::PALFilms) FrontEnd::PALFilms = { "FrontEnd::palFilms", 0x002D198C };
    constinit decltype(FrontEnd::FilmLanguages) FrontEnd::FilmLanguages = { "FrontEnd::filmLanguages", 0x00288318 };
    constinit GPointer<FilmEntry>::Resolved FrontEnd::Films = { "FrontEnd::films", 0x0029D9C0 };
    /// @note The text the front end's update compares the page with (0x12438A) and loads between pages
    ///       (0x1244A2).
    constinit GPointer<const char>::Resolved FrontEnd::EmptyMovie = { "FrontEnd::emptyMovie", 0x002932E0 };

    /// @note USA 0x26B53C selects the stage in EBX. The palette follows the stage on the stack, ret 8.
    constinit decltype(DrawPalette::Select) DrawPalette::Select = { "D3DDevice::SetPalette", Stdcall, { 0x0026B530, "53 8B 5C 24 08 56 8B 35 ? ? ? ? 8B 84 9E 98 0F 00 00" } };
    constinit decltype(RenderWareState::SetVertexProgram) RenderWareState::SetVertexProgram = { "RenderWareState::setVertexProgram", Cdecl, { 0x0002F400, "8B 44 24 04 39 05 ? ? ? ? 74 0B 50 A3 ? ? ? ? E8 ? ? ? ? C3" } };
    constinit decltype(RenderWareState::SetPixelProgram) RenderWareState::SetPixelProgram = { "RenderWareState::setPixelProgram", Cdecl, { 0x0002F430, "8B 44 24 04 39 05 ? ? ? ? 74 15 50 A3 ? ? ? ? E8 ? ? ? ? A1 ? ? ? ? A3 ? ? ? ? C3" } };
    constinit decltype(RenderWareState::Open) RenderWareState::Open = { "RenderWareState::open", Cdecl, { 0x0002DF30, "56 BE 01 00 00 00 57 33 FF B8 02 00 00 00 57" } };
    constinit decltype(RenderWareState::Current) RenderWareState::Current = { "RenderWareState::current", 0x002B2A48 };
    constinit decltype(RenderWareState::Parameters) RenderWareState::Parameters = { "RenderWareState::parameters", 0x002B29D8 };
    constinit decltype(Draw2D::State) Draw2D::State = { "Draw2D::state", 0x002F3650 };
    /// @note ApplyMaterial: mov eax, [esi*4+material]; cmp [esi*4+AppliedTextures], eax (0x29FB0).
    constinit GPointer<bjit::guest::Address>::Resolved Draw2D::Material = { "Draw2D::material", 0x0056EF30 };
    constinit GPointer<bjit::guest::Address>::Resolved Draw2D::AppliedTextures = { "Draw2D::appliedTextures", 0x002B29B8 };
    constinit GPointer<bjit::guest::Address>::Resolved Draw2D::AppliedMaterial = { "Draw2D::appliedMaterial", 0x002F36EC };
    /// @note Clip: mov dword ptr [Clipping], 1 (0xD5002).
    constinit GPointer<std::uint32_t>::Resolved Draw2D::Clipping = { "Draw2D::clipping", 0x002F36D4 };
    /// @note ApplyMaterial: mov eax, [edi*4+StageStateChangeCount]; mov eax, [StageStateChanges + edi*4 +
    ///       change*16]; mov ecx, [esi+StageStates]; mov [esi+StageStateChanged], 0 (0x29F40).
    constinit GPointer<std::uint32_t>::Resolved Draw2D::StageStates = { "Draw2D::stageStates", 0x0056EB00 };
    constinit GPointer<std::uint32_t>::Resolved Draw2D::StageStateChanged = { "Draw2D::stageStateChanged", 0x0056ED20 };
    constinit GPointer<std::uint32_t>::Resolved Draw2D::StageStateChanges = { "Draw2D::stageStateChanges", 0x0056E660 };
    constinit GPointer<std::uint32_t>::Resolved Draw2D::StageStateChangeCount = { "Draw2D::stageStateChangeCount", 0x0056ED00 };
    /// @note ApplyMaterial: mov esi, [edi*4+RenderStateChanges]; mov eax, [esi*4+RenderStates]; mov
    ///       [esi*4+RenderStateChanged], 0 (0x29F02); the count at [RenderStateChangeCount].
    constinit GPointer<std::uint32_t>::Resolved Draw2D::RenderStates = { "Draw2D::renderStates", 0x0056E860 };
    constinit GPointer<std::uint32_t>::Resolved Draw2D::RenderStateChanged = { "Draw2D::renderStateChanged", 0x0056EF40 };
    constinit GPointer<std::uint32_t>::Resolved Draw2D::RenderStateChanges = { "Draw2D::renderStateChanges", 0x0056F1E0 };
    constinit GPointer<std::uint32_t>::Resolved Draw2D::RenderStateChangeCount = { "Draw2D::renderStateChangeCount", 0x0056EF20 };
    constinit decltype(Draw2D::TextFont) Draw2D::TextFont = { "Draw2D::textFont", 0x002F433C };
    /// @note The front end's draw tests VertexCount before its flush: mov eax, [0x2F3710] (0x121ECD).
    constinit GPointer<std::uint32_t>::Resolved Batch2D::VertexCount = { "Batch2D::vertexCount", 0x002F3710 };
    constinit GPointer<Batch2D::Vertex>::Resolved Batch2D::Vertices = { "Batch2D::vertices", 0x00563120 };
    /// @note Apt's mask: movss [depth], xmm0 after it flushes (0xDA424).
    constinit GPointer<float>::Resolved Batch2D::Depth = { "Batch2D::depth", 0x002F3668 };
    constinit GPointer<std::uint32_t>::Resolved Batch2D::Primitive = { "Batch2D::primitive", 0x002F3640 };

    constinit GPointer<HUDAnchor>::Resolved PlayerHUD::Anchors = { "PlayerHUD::anchors", 0x002AD968 };
    constinit GPointer<float>::Resolved PlayerHUD::MiddleHeight = { "PlayerHUD::middleHeight", 0x002AD9BC };
    /// @note The player's HUD gives it to the reticle it makes: mov [eax], 0x290F64 (0x1308FE).
    constinit decltype(Reticle::Table) Reticle::Table = { "Reticle::table", 0x00290F64 };
    /// @note Drawn through Batch2D::TexturedRectangles by Draw2D::text (0xD987B).
    constinit decltype(Pickups::Positions) Pickups::Positions = { "Pickups::positions", 0x002EDB00 };
    constinit GPointer<float>::Resolved Pickups::Coordinates = { "Pickups::coordinates", 0x002EEAE0 };
    constinit decltype(Pickups::Prompts) Pickups::Prompts = { "Pickups::prompts", 0x002AB72C };

    /// @note Called through a disc job's callback: (job, stream).
    constinit GPointer<void>::Resolved SoundStreams::Closed = { "SoundStreams::closed", { 0x00141040, "8B 44 24 04 8B 50 0C 53" }, SymbolKind::Function };
    constinit GPointer<void>::Resolved SoundStreams::ReadFinished = { "SoundStreams::readFinished", { 0x00141090, "8B 44 24 04 8B 50 0C 56" }, SymbolKind::Function };

    /// @note An import, which no code shows.
    constinit GFunction<GPointer<std::uint8_t>(std::uint32_t)>::Resolved Kernel::MmAllocateContiguousMemory = { "Kernel::MmAllocateContiguousMemory", Stdcall, { 0x80000000 | 165, {} } };

    /// @note StringTable::Lookup is called on it (0x11A695).
    constinit GPointer<bjit::guest::Address>::Resolved StringTable::Current = { "StringTable::current", 0x002D45D8 };
    constinit GPointer<std::uint32_t>::Resolved StringTable::HashTable = { "StringTable::hashTable", 0x002AC908 };

    constinit GPointer<void>::Resolved ConfirmWarning::Title = { "ConfirmWarning::title", 0x002EC600 };
    constinit GPointer<void>::Resolved ConfirmWarning::Body = { "ConfirmWarning::body", 0x002EC8F8 };
    /// @note push esi; xor edx, edx; test ebx, ebx.
    constinit GFunction<void()>::Resolved ConfirmWarning::SetText = { "ConfirmWarning::setText", Cdecl, { 0x0011A4A0, "56 33 D2 85 DB 57 8B F8 8B CB 74" } };

    constinit decltype(gpPool) gpPool = { "gpPool", 0x002EC988 };
    constinit GPointer<apt::ActionInterpreter>::Resolved gAptActionInterpreter = { "gAptActionInterpreter", 0x00562C08 };
    /// @note FrontEnd::RebuildText runs while it is 1.
    constinit GPointer<std::uint32_t>::Resolved aptReady = { "aptReady", 0x002ED408 };
    constinit GPointer<std::uint32_t>::Resolved aptTick = { "aptTick", 0x002EC9C8 };
    /// @note Castaway's AptUserFunctions; installAptFuncs stores each, AptInitialize keeps the pointer at
    ///       0x2F4304.
    constinit GPointer<apt::UserFunctions>::Resolved gAptFuncs = { "gAptFuncs", 0x00562B58 };
    /// @note 42 stores into gAptFuncs, then ret; given by its address alone, as no short code tells those stores
    ///       apart.
    constinit GFunction<void()>::Resolved installAptFuncs = { "installAptFuncs", Cdecl, { 0x00121CB0, {} } };
    /// @note The C runtime's heap: malloc(size), realloc(block, size), free(block).
    constinit GFunction<GPointer<void>(std::uint32_t)>::Resolved Allocator::Malloc = { "Allocator::malloc", Cdecl, { 0x000A1E2F, "FF 35 ? ? ? ? FF 74 24 08 E8 ? ? ? ? 59 59 C3" } };
    constinit GFunction<GPointer<void>(GPointer<void>, std::uint32_t)>::Resolved Allocator::Realloc = { "Allocator::realloc", Cdecl, { 0x000A394A, "6A 10 68 ? ? ? ? E8 ? ? ? ? 33 FF 39 7D 08" } };
    constinit GFunction<void(GPointer<void>)>::Resolved Allocator::Free = { "Allocator::free", Cdecl, { 0x000A3791, "6A 0C 68 ? ? ? ? E8 ? ? ? ? 33 F6 39 75 08" } };
    /// @note Twenty-nine callers, the prop constructors among them (0x1CFFEB, 0x1D1814), which pass the arenas at 0x2D12E8.
    constinit decltype(Allocator::Reserve) Allocator::Reserve = { "Allocator::reserve", Cdecl, { { 0x001F3FC0 }, "56 8B F0 8A 86 70 03 00 00 84 C0 75 28 A1" } };

    /// @note Returns at once unless the front end's flags at +0x390F and +0x3913 are set; then Draw2D::begin
    ///       (0x121E7D), the films' surface (0x1217C0, the front end in EAX), AptDisplay (0x121EC1),
    ///       Batch2D::flush, Draw2D::end (0x121EDB) and Draw2D::ApplyMaterial. Each state's render calls it, the
    ///       front end from [0x2D199C] (0x20B91B to 0x20BC0A, 0x20F883).
    constinit GFunction<void()>::Resolved FrontEnd::Draw = { "FrontEnd::draw", Cdecl, { 0x00121E60, "8A 87 0F 39 00 00 84 C0 56 0F 84 ? ? ? ? 8A 87 13 39 00 00 84 C0 0F 84" } };
    /// @note On the player at 0x2ED40C, while the byte at 0x2ED408 is 1.
    constinit GFunction<void()>::Resolved FrontEnd::RebuildText = { "FrontEnd::rebuildText", Cdecl, { 0x000ECA90, "A1 ? ? ? ? 85 C0 74 1C 8B 40 18 8B 08 56 8B 71 50" } };
    constinit decltype(SoundSystem::Current) SoundSystem::Current = { "SoundSystem::current", 0x002D0D60 };
    /// @note sprintf("%d", number), then plays the sound named that (0x1489D0, 0x148BF0).
    constinit GFunction<void(std::uint32_t)>::Resolved FrontEnd::PlaySound = { "FrontEnd::playSound", Cdecl, { 0x0011A610, "A1 ? ? ? ? 8B 54 24 04 8B 88 C8 D3 00 00" } };
    /// @note Looks for "f_scroll", "f_map" and "p_scroll" in the name (0x2AC288, 0x2AC28C, 0x2AC284) and keeps
    ///       the number where it finds one: f_scroll's at 0x2F4160, 0x2F4148 and 0x2F4174, f_map's at 0x2F4128,
    ///       p_scroll's at 0x2F4144.
    constinit decltype(FrontEnd::SoundNames) FrontEnd::SoundNames = { "FrontEnd::soundNames", 0x002AC284 };
    constinit GFunction<std::uint32_t(std::uint32_t, std::uint32_t, GPointer<const char>)>::Resolved FrontEnd::LoadSound = { "FrontEnd::loadSound", Cdecl, { 0x00113DE0, "A1 ? ? ? ? 56 57 8B 7C 24 14 50 57 E8" } };
    /// @note Calls installAptFuncs (0x122037), then AptAllocatorInitialize (0x12205C) and AptInitialize
    ///       (0x1220F3).
    constinit GPointer<void>::Resolved FrontEnd::StartApt = { "FrontEnd::startApt", { 0x00121FC0, "55 8B EC 83 E4 F0 83 EC 48 A1 ? ? ? ? 0F" }, SymbolKind::Function };
    /// @note The four movie slots at +0x13A8, 0x8C4 apart, then AptShutdown (0x122265) and a jump to
    ///       AptAllocatorShutdown (0x12226F).
    constinit GPointer<void>::Resolved FrontEnd::StopApt = { "FrontEnd::stopApt", { 0x00122210, "56 57 8D B3 A8 13 00 00 BF 04 00 00 00" }, SymbolKind::Function };
    /// @note 77 calls, each after mov ecx, name and push function.
    constinit GPointer<void>::Resolved FrontEnd::RegisterNative = { "FrontEnd::registerNative", { 0x00112FC0, "53 8B 5C 24 08 8B C1" }, SymbolKind::Function };
    /// @note Sets Game + 0x20264 and clears the profile state (0x113550).
    constinit GFunction<void(GPointer<const char>)>::Resolved FrontEnd::StartBootCheckProfile = { "FrontEnd::StartBootCheckProfile", Cdecl, { 0x00113550, "A1 ? ? ? ? B9 01 00 00 00 89 88 ? ? ? ? A1" } };
    /// @note Compares the settings at Game + 0x2014C with a copy of the profile's (0x2D1984 + 0x20); where they
    ///       differ and the object at 0x2D19B4 allows it (+0x6A5 clear), sets Game + 0x20264 and starts the save
    ///       (0x2AC348 = 6); else calls 0x1F8B50 on FrontEndState (Game + 0x20220), which goes back (0x114E00).
    constinit GFunction<void(GPointer<const char>)>::Resolved FrontEnd::StartAutosaveSettings = { "FrontEnd::StartAutosaveSettings", Cdecl, { 0x00114E00, "55 8B EC 83 E4 F8 81 EC C0 00 00 00 A1 ? ? ? ? 8B 90 54 01 02 00" } };
    /// @note atoi of its first parameter; for 0, sets the front end's start listener (0x11A750).
    constinit GFunction<void(GPointer<const char>)>::Resolved FrontEnd::ListenForPlayer = { "FrontEnd::ListenForPlayer", Cdecl, { 0x0011A7F0, "8B 44 24 04 50 E8 ? ? ? ? 83 C4 04 85" } };
    /// @note Searches the 0x70 entries of 0x14 bytes at +0xC for the hash or a free one.
    constinit GPointer<void>::Resolved FrontEnd::BindVariable = { "FrontEnd::bindVariable", { 0x001146A0, "33 C0 8D 4F 0C 8B 11 3B D6 74 13 83 FA FF 74 0E 40 83 C1 14 83 F8 70 7C EC" }, SymbolKind::Function };
    /// @note pfnLoadAnimation calls it first; the widescreen "%s_wide" lookup at 0x122421.
    constinit GFunction<GPointer<const ContainerEntry>(InRegister<bjit::guest::Register::EAX, GPointer<const char>>, GPointer<FrontEnd>)>::Resolved FrontEnd::FindMovie = { "FrontEnd::findMovie", Stdcall, { 0x00114280, "83 EC 08 53 55 56 57 8B F0" } };
    /// @note From +0x3840 to +0x3860.
    constinit GPointer<void>::Resolved FrontEnd::RememberPage = { "FrontEnd::rememberPage", { 0x00112CA0, "8D ? ? ? ? 00 6A 20 51" }, SymbolKind::Function };
    /// @note Slot 0 of the state's vtable at 0x295314, which Game+0x20220 holds: registers StartGame and its kin,
    ///       then slot 1 of the 14 groups (0x20F470 to 0x20F4EB).
    constinit GPointer<void>::Resolved FrontEndState::Enter = { "FrontEndState::enter", { 0x0020F280, "55 8B EC 83 E4 F0 51 53 8B D9 8B 43 04" }, SymbolKind::Function };
    /// @note Slot 1; calls slot 2 of the groups that update.
    constinit GPointer<void>::Resolved FrontEndState::Update = { "FrontEndState::update", { 0x0020ECF0, "55 8B EC 83 E4 F8 83 EC 10 53" }, SymbolKind::Function };
    /// @note Slot 3.
    constinit GPointer<void>::Resolved FrontEndState::Leave = { "FrontEndState::leave", { 0x0020CFC0, "55 8B EC 83 E4 F8 53 55 56 57 8B" }, SymbolKind::Function };

    /// @note Sets the 2D flags at 0x2F3694 and 0x2F3714; the front end's (0x121E7D) and the HUD's.
    /// @note USA 0xD9ADF calls this after computing the projection. 0x121A96 resumes the same state.
    constinit decltype(Draw2D::Restore) Draw2D::Restore = { "Draw2D::restore", Cdecl, { 0x000D72A0, "A1 ? ? ? ? 53 56 57 33 DB 50 89 1D" } };
    /// @note Each selector compares ESI with its cached index, then tests the batch count before changing it.
    constinit decltype(Draw2D::SetAddressing) Draw2D::SetAddressing = { "Draw2D::setAddressing", Cdecl, { 0x000D5050, "3B 35 ? ? ? ? 0F 84 87 00 00 00 A1" } };
    constinit decltype(Draw2D::SetFiltering) Draw2D::SetFiltering = { "Draw2D::setFiltering", Cdecl, { 0x000D50F0, "3B 35 ? ? ? ? 0F 84 84 00 00 00 A1" } };
    constinit decltype(Draw2D::SetBlend) Draw2D::SetBlend = { "Draw2D::setBlend", Cdecl, { 0x000D5190, "3B 35 ? ? ? ? 0F 84 D7 00 00 00 A1" } };
    constinit decltype(Draw2D::SetPrimitive) Draw2D::SetPrimitive = { "Draw2D::setPrimitive", Cdecl, { 0x000D52D0, "3B 35 ? ? ? ? 0F 84 C2 00 00 00 A1" } };
    constinit GFunction<void()>::Resolved Draw2D::Begin = { "Draw2D::begin", Cdecl, { 0x000D99A0, "83 EC 20 B8 01 00 00 00 53 33 C9 56 A3 ? ? ? ? A2" } };
    constinit GFunction<void(GPointer<const Font>, GPointer<const char16_t>, float, float, float, GPointer<const std::array<float, 4>>)>::Resolved Draw2D::Text = { "Draw2D::text", Stdcall, { 0x000D9600, "55 8B EC 81 EC 9C 00 00 00 8B 45 0C 0F B7 00" } };
    /// @note The front end's from 0x121EDB.
    constinit GFunction<void()>::Resolved Draw2D::End = { "Draw2D::end", Cdecl, { 0x000D3740, "A1 ? ? ? ? 85 C0 8B 0D ? ? ? ? BA 01 00 00 00 75 18" } };
    constinit GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<const std::array<float, 2>>>, InRegister<bjit::guest::Register::ECX, GPointer<const std::array<float, 2>>>)>::Resolved Draw2D::Clip = { "Draw2D::clip", Cdecl, { 0x000D4F10, "83 EC 1C 53 55 56 8B F0 A1 ? ? ? ? 85 C0 57 8B F9 76 05" } };
    /// @note Binds each stage's texture from the material at 0x56EF30 where it differs from what it last bound
    ///       (0x2B29B8).
    constinit GFunction<void()>::Resolved Draw2D::ApplyMaterial = { "Draw2D::applyMaterial", Cdecl, { 0x00029EF0, "51 A1 ? ? ? ? 53 55 33 DB 3B C3 56 57" } };
    /// @note The title's fade draws one over the whole screen.
    constinit GFunction<void(GPointer<const float>)>::Resolved Draw2D::SolidRectangle = { "Draw2D::solidRectangle", Cdecl, { 0x000D71A0, "55 8B EC 83 EC 18 8B 45 08 8B 08 F3 0F 10 40 08 F3 0F 58 00" } };

    /// @note Where the material is about to change, and before Draw2D::end.
    constinit GFunction<void()>::Resolved Batch2D::Flush = { "Batch2D::flush", Cdecl, { 0x000D4C50, "F6 05 ? ? ? ? 10 75 15 56 57 B9 08 00 00 00 BE" } };
    constinit GFunction<void(GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)>::Resolved Batch2D::SolidRectangles = { "Batch2D::solidRectangles", Cdecl, { 0x000D6AA0, "55 8B EC 83 EC 24 53 56 57 8B F8 A1 ? ? ? ? BE 02 00 00 00" } };
    constinit GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<const float>>, InRegister<bjit::guest::Register::ECX, GPointer<const float>>, GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)>::Resolved Batch2D::TexturedStrip = { "Batch2D::texturedStrip", Cdecl, { 0x000D6850, "55 8B EC 83 EC 20 53 8B 5D 10 56 57 8B F8 83 3D ? ? ? ? 02 0F 84 ? ? ? ? E8 ? ? ? ? BE 03 00 00 00" } };
    constinit GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<const float>>, InRegister<bjit::guest::Register::ECX, GPointer<const float>>, GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)>::Resolved Batch2D::TexturedRectangles = { "Batch2D::texturedRectangles", Cdecl, { 0x000D6C00, "55 8B EC 83 EC 20 53 8B 5D 10 56 57 8B F8 83 3D ? ? ? ? 02 0F 84 ? ? ? ? E8 ? ? ? ? BE 01 00 00 00" } };

    /// @note The world's camera: the camera's view at +0x740 is the display's camera's target while the player
    ///       plays (0x15A960); the zoom's update reads Active (0x1BB2BF).
    constinit decltype(RenderCamera::Begin) RenderCamera::Begin = { "RenderCamera::begin", Cdecl, { 0x0002B830, "55 8B EC 83 E4 F0 83 EC 4C 56 8B 75 0C 89 35 ? ? ? ? 8B 46 04 50" } };
    constinit decltype(CameraState::Select) CameraState::Select = { "CameraState::select", Cdecl, { 0x0016F770, "55 8B EC 83 E4 F0 83 EC 48 8B 42 58 89 44 24 04 8B 40 04 8B 88 80 00 00 00" } };
    constinit decltype(Camera::Current) Camera::Current = { "Camera::current", 0x002D12B8 };
    /// @note and esp, -16; sub esp, 0x98; the display's camera in EDI.
    constinit GFunction<void(InRegister<bjit::guest::Register::EDI, GPointer<GameCamera>>)>::Resolved GameCamera::Update = { "GameCamera::update", Cdecl, { 0x000D2F40, "55 8B EC 83 E4 F0 81 EC 98 00 00 00 53" } };
    /// @note mov eax, [esi+4]; test eax, eax: the list in ESI.
    constinit GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<DrawList>>)>::Resolved DrawList::Draw = { "DrawList::draw", Cdecl, { 0x00176F60, "8B 46 04 85 C0 74 13 8B 4E" } };

    /// @note Reads the AI's brain at [esi+0x324] and its Kind at +0x90, then the aligned block in EBX.
    constinit GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<Character>>, InRegister<bjit::guest::Register::EBX, GPointer<const std::array<float, 4>>>)>::Resolved Character::Place = { "Character::place", Cdecl, { 0x001CCCA0, "55 8B EC 83 E4 F0 83 EC 5C 57" } };
    /// @note Combines the hash with the model's suffix (0xC09F0), looks the model up (0x1F83E0) and, where it is
    ///       loaded, stores it at [[ebx+0x258]+0xC]; the game's swap calls it first (0x1E88E5), as the
    ///       character's construction does for one the AI runs (0x1DA8B2).
    constinit GFunction<void(InRegister<bjit::guest::Register::EBX, GPointer<Character>>, std::uint64_t)>::Resolved Character::SetWeaponModel = { "Character::setWeaponModel", Stdcall, { 0x001C5CD0, "8B 44 24 04 8B 4C 24 08 8B D0 81" } };
    /// @note mov al, [ecx+0x8E1]; cmp al, 3: the character's HealthPacks against HealthPackLimit.
    constinit GFunction<bool(InRegister<bjit::guest::Register::ECX, GPointer<Character>>)>::Resolved Character::TakeHealthPack = { "Character::takeHealthPack", Cdecl, { 0x001EA6B0, "8A 81 E1 08 00 00 3C 03 56 75" } };
    /// @note sub esp, 8; the character in EAX, read as a health fraction (0x15BB0) before the mode at [esp+0x14].
    constinit GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<Character>>, std::uint32_t)>::Resolved Character::UseHealthPack = { "Character::useHealthPack", Stdcall, { 0x001EA730, "83 EC 08 56 57 8B F8 8B CF E8" } };
    /// @note Constructs the character (0x1E03D0), sets Type to Player, then makes two empty slots (0x1E67F3 to
    ///       0x1E6836).
    constinit GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<Character>>, std::uint32_t)>::Resolved Character::SetUpPlayer = { "Character::setUpPlayer", Stdcall, { 0x001E6770, "53 56 57 8B F0 6A 01 8B DE E8" } };

    /// @note Stores the count at [esi+0x42] and the allocation of four bytes a slot at [esi+0x20], each cleared.
    constinit GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<Inventory>>, InRegister<bjit::guest::Register::EAX, std::uint32_t>)>::Resolved Inventory::SetSlots = { "Inventory::setSlots", Cdecl, { 0x001C2650, "57 0F BE F8 88 46 42 C1 E7 02 B8" } };
    /// @note Reads Busy at [eax+0x45], then the first two entries of [eax+0x20].
    constinit GFunction<bool(InRegister<bjit::guest::Register::EAX, GPointer<Inventory>>, std::uint32_t)>::Resolved Inventory::CanTake = { "Inventory::canTake", Stdcall, { 0x001B5410, "8A 48 45 84 C9 53 75 2A 8B 40 20" } };
    /// @note and esp, -16; sub esp, 0xA4; the inventory's update calls it at 0x1F07C2.
    constinit GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<Inventory>>)>::Resolved Inventory::Take = { "Inventory::take", Cdecl, { 0x001E2920, "55 8B EC 83 E4 F0 81 EC A4 00 00 00 53 56 8B F0" } };
    /// @note Called at 0x1EB834 with the loadout at the world's +0x3F0.
    constinit GFunction<void(InRegister<bjit::guest::Register::EBX, GPointer<Loadout>>, InRegister<bjit::guest::Register::EAX, std::uint32_t>)>::Resolved Loadout::Save = { "Loadout::save", Cdecl, { 0x001C8D20, "55 8B EC 83 E4 F0 83 EC 18 8B 0D" } };
    /// @note Clears Ammo at [esi+0x14] first; called at 0x1DECE0.
    constinit GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<Loadout>>, GPointer<const void>)>::Resolved Loadout::SetDefault = { "Loadout::setDefault", Stdcall, { 0x001B7800, "33 C0 89 46 14 89 46 18 89 46 1C" } };

    /// @note The mission update at 0x1F1298 reads the table before calling 0x1E7FF0.
    constinit decltype(MissionObjects::Current) MissionObjects::Current = { "MissionObjects::current", 0x002D45D0 };
    /// @note Player initialization at 0x1E6850 passes the character in ESI after setting its diameter.
    constinit decltype(Character::RefreshCollider) Character::RefreshCollider = { "Character::refreshCollider", Cdecl, { 0x001BE010, "55 8B EC 83 E4 F0 83 EC 1C 8B 86 B8 00 00 00 8B 48 58 83 39 05" } };
    /// @note Passed in EDX to the pool check at 0x1B264B.
    constinit decltype(Character::SetPosition) Character::SetPosition = { "Character::setPosition", Cdecl, { 0x001CE660, "55 8B EC 83 E4 F0 83 EC 28 0F 28 00 56 8B F1 57" } };
    constinit decltype(Character::TakeDamage) Character::TakeDamage = { "Character::takeDamage", Stdcall, { 0x001E74B0, "55 8B EC 83 E4 F0 83 EC 74 8B 55 14 0F 57 C0 53" } };
    constinit decltype(Character::Die) Character::Die = { "Character::die", Stdcall, { 0x00205C60, "55 8B EC 83 E4 F0 83 EC 24 53 8B 5D 0C 56 8B F0" } };
    constinit decltype(Character::DeathManager) Character::DeathManager = { "Character::deathManager", 0x002D19B0 };
    constinit decltype(FormationMember::Destination) FormationMember::Destination = { "FormationMember::destination", Stdcall, { 0x001A0050, "55 8B EC 83 E4 F0 81 EC A4 00 00 00 53 8B 5D 08 56" } };
    /// @note 0x1B0F90 checks the aligned point in ESI from the character reached via the navigation owner.
    constinit decltype(AINavigation::CanStep) AINavigation::CanStep = { "AINavigation::canStep", Cdecl, { 0x001AF3A0, "8B 81 10 03 00 00 8B 80 8C 00 00 00 05 A0 00 00 00 51 E8 ? ? ? ? C3" } };
    /// @note The sidestep at 0x1B0CBB passes navigation in EAX, point in EDI and one for direct movement.
    constinit decltype(AINavigation::Step) AINavigation::Step = { "AINavigation::step", Stdcall, { 0x0018D6E0, "F3 0F 10 05 ? ? ? ? 56 8B F0 8B 86 10 03 00 00 C6 80 E4 06 00 00 00" } };
    constinit decltype(AIBrain::Animate) AIBrain::Animate = { "AIBrain::animate", Cdecl, { 0x0017E280, "8A 86 34 02 00 00 83 EC 10 84 C0 0F 84 81 01 00" } };
    constinit decltype(AIBrain::Perceive) AIBrain::Perceive = { "AIBrain::perceive", Stdcall, { 0x001AD440, "55 8B EC 83 E4 F0 83 EC 64 53 56 57 8B 7D 08 8B" } };
    constinit decltype(ThreatList::Nearest) ThreatList::Nearest = { "ThreatList::nearest", Cdecl, { 0x001C2F30, "55 8B EC 83 E4 F0 83 EC 24 8B 15 ? ? ? ? F3 0F 10 51 0C 0F 28 21" } };
    constinit decltype(ThreatList::Gather) ThreatList::Gather = { "ThreatList::gather", Stdcall, { 0x001C30D0, "55 8B EC 83 E4 F0 83 EC 24 53 56 57 8B 3D ? ? ? ? 8B 87 B4 79 00 00" } };
    constinit decltype(CharacterList::Insert) CharacterList::Insert = { "CharacterList::insert", Cdecl, { 0x001B6770, "8B 46 04 57 33 FF 85 C0 7E 16 8B 46 0C 8D 49 00 83 38 00 74 0F 8B 4E 04" } };
    constinit decltype(Soldier::Initialize) Soldier::Initialize = { "Soldier::initialize", Stdcall, { 0x001E03D0, "55 8B EC 83 E4 F0 83 EC 08 56 57 8B C3 E8 ? ? ? ? 8B 03 8B CB" } };
    constinit decltype(SoldierRig::Initialize) SoldierRig::Initialize = { "SoldierRig::initialize", Stdcall, { 0x0017EAE0, "55 8B EC 83 E4 F0 83 EC 18 0F 57 C0 83 C8 FF 53 33 DB 57 89" } };
    constinit decltype(AnimationStorage::Current) AnimationStorage::Current = { "AnimationStorage::current", 0x002D12C8 };
    constinit decltype(BehaviourGroup::Construct) BehaviourGroup::Construct = { "BehaviourGroup::construct", Stdcall, { 0x001979E0, "83 EC 14 A1 ? ? ? ? 53 56 57 33 DB 89 44 24 18 89 5C 24 14 55 EB 08" } };
    constinit decltype(BehaviourGroup::Release) BehaviourGroup::Release = { "BehaviourGroup::release", Stdcall, { 0x00189970, "55 8B 6C 24 08 8B 85 C4 00 00 00 48 56 57 8B BD 44 03 00 00 74 0F" } };
    constinit decltype(BehaviourGroup::Initialize) BehaviourGroup::Initialize = { "BehaviourGroup::initialize", Cdecl, { 0x001AE8D0, "83 EC 08 53 55 33 DB 57 89 9E 40 0A 00 00 89 9E 44 0A 00 00 33 FF" } };

    constinit decltype(CharacterPool::Create) CharacterPool::Create = { "CharacterPool::create", Stdcall, { 0x001AF880, "55 8B EC 83 E4 F0 83 EC 68 A1 ? ? ? ? 53 8B 5D 30 56 8B B0 DC 2C 02 00" } };
    constinit decltype(CharacterPool::MakeRoom) CharacterPool::MakeRoom = { "CharacterPool::makeRoom", Cdecl, { 0x001E6860, "8B 82 B4 79 00 00 8B 8A B8 79 00 00 81 C2 B0 79" } };
    constinit decltype(CharacterPool::Release) CharacterPool::Release = { "CharacterPool::release", Stdcall, { 0x001DA1A0, "A1 ? ? ? ? 53 55 8B 6C 24 10 56 57 50 8B DD" } };
    constinit decltype(CharacterPool::ReleaseUnit) CharacterPool::ReleaseUnit = { "CharacterPool::releaseUnit", Cdecl, { { 0x001DA2F0 }, "8B 86 B4 79 00 00 57 33 FF 85 C0 7E 2A 8D 49 00 8B 86 BC 79 00 00" } };
    constinit decltype(CharacterSpawn::Spawn) CharacterSpawn::Spawn = { "CharacterSpawn::spawn", Cdecl, { 0x001B3030, "8B 46 44 8B 56 40 0F B6 4E 14 53 8B 5E 10 57 8B" } };
    constinit decltype(Bullet::Step) Bullet::Step = { "Bullet::step", Stdcall, { 0x001E26E0, "55 8B EC 83 E4 F0 83 EC 64 53 56 8B F0 8A 86 88 00 00 00" } };
    /// @note Called by the world at 0x1F1222. Reads the world delta at +0x1C, then steps 36 shots at +0x20 and 16 at +0x6E0.
    constinit decltype(BulletPool::Update) BulletPool::Update = { "BulletPool::update", Stdcall, { 0x001E28C0, "A1 ? ? ? ? F3 0F 10 40 1C 53 55 8B 6C 24 0C 56 F3 0F 11 44 24 10" } };
    constinit decltype(BulletPool::Spawn) BulletPool::Spawn = { "BulletPool::spawn", Stdcall, { 0x001DB7B0, "55 8B EC 83 E4 F0 83 EC 0C 56 8B F2 33 C0 81 C6 E0 06 00 00" } };
    constinit decltype(CompactProp::Change) CompactProp::Change = { "CompactProp::change", Stdcall, { 0x001E3DB0, "53 55 56 8B F0 8B 86 A4 01 00 00 83 F8 FF 74 13" } };
    constinit decltype(CompoundProp::Change) CompoundProp::Change = { "CompoundProp::change", Stdcall, { 0x001E4B80, "8B 4C 24 04 53 55 56 57 8B F0 8B 86 A0 01 00 00" } };
    constinit decltype(CharacterPool::Current) CharacterPool::Current = { "CharacterPool::current", 0x002D1980 };
    /// @note Dispatches by definition kind, ret 0x14.
    constinit decltype(CharacterSpawn::Create) CharacterSpawn::Create = { "CharacterSpawn::create", Stdcall, { 0x001B2BC0, "8B 44 24 08 55 8B 28 83 FD 09 56 8B 74 24 0C" } };
    /// @note Seven callers, one for each enemy kind's branch of Create and the dispatcher's (0x1B278F to 0x1B29AF).
    constinit decltype(CharacterSpawn::Enlist) CharacterSpawn::Enlist = { "CharacterSpawn::enlist", Stdcall, { { 0x001B2640 }, "8B 15 ? ? ? ? 57 0F B6 7E 57 E8 ? ? ? ? 84 C0 75 06 33 C0 5F C2 2C 00" } };
    /// @note Called at 0x1E1900 with the record in EAX and the object made for it in ECX.
    constinit decltype(CharacterSpawn::Initialize) CharacterSpawn::Initialize = { "CharacterSpawn::initialize", Stdcall, { { 0x00189160 }, "8B 54 24 08 0F 57 C0 53 56 8B F0 8B 44 24 0C 89 41 08" } };
    /// @note Called at 0x1E824A and 0x1E826F over the two lists of spawns.
    constinit decltype(CharacterSpawn::Update) CharacterSpawn::Update = { "CharacterSpawn::update", Cdecl, { { 0x001B3070 }, "56 8B F0 8A 46 28 84 C0 0F 84 A3 00 00 00 8B 46 2C" } };
    constinit decltype(CharacterSpawn::Methods) CharacterSpawn::Methods = { "CharacterSpawn::methods", 0x0028EEF0 };
    /// @note Stored at 0x1D85AA as the object of a kind 55 record is made.
    constinit decltype(HoldOrder::Methods) HoldOrder::Methods = { "HoldOrder::methods", 0x0028F06C };
    constinit decltype(UnitAction::Type27) UnitAction::Type27 = { "UnitAction::type27", 0x0028F0B8 };
    constinit decltype(UnitAction::Type39) UnitAction::Type39 = { "UnitAction::type39", 0x0028EB18 };
    constinit decltype(UnitAction::Type40) UnitAction::Type40 = { "UnitAction::type40", 0x0028EAA4 };
    constinit decltype(UnitAction::Type41) UnitAction::Type41 = { "UnitAction::type41", 0x0028F110 };
    constinit decltype(UnitAction::Type42) UnitAction::Type42 = { "UnitAction::type42", 0x0028F0CC };
    constinit decltype(MissionObjects::UpdateContinuous) MissionObjects::UpdateContinuous = { "MissionObjects::updateContinuous", Stdcall, { { 0x001B8D50 }, "8B 46 48 53 8B 1D ? ? ? ? 55 8B 6C 24 0C 83 C3 30 85 C0 57 74 37" } };
    constinit decltype(MissionObjects::ClearTarget) MissionObjects::ClearTarget = { "MissionObjects::clearTarget", Cdecl, { { 0x001B7E60 }, "8B 89 78 03 00 00 BA 01 00 00 00 53 D3 E2 8B 48 70" } };
    constinit decltype(MissionObjects::FindTarget) MissionObjects::FindTarget = { "MissionObjects::findTarget", Stdcall, { { 0x001B7EF0 }, "53 55 8B 6C 24 0C 56 57 8B F8 8B 5F 70 85 DB 74 2B 0F B7 77 14" } };
    constinit decltype(MissionObjects::FindArea) MissionObjects::FindArea = { "MissionObjects::findArea", Stdcall, { { 0x001B7F70 }, "53 55 8B 6C 24 0C 56 57 8B F8 8B 5F 48 85 DB 74 2B 0F B7 37" } };
    constinit decltype(MissionObjects::Update) MissionObjects::Update = { "MissionObjects::update", Stdcall, { { 0x001E7FF0 }, "51 A1 ? ? ? ? 83 C0 30 53 89 44 24 04 8B 46 48 55 33 DB 3B C3 57 BD 03 00 00 00" } };
    constinit decltype(CharacterModels::Relocate) CharacterModels::Relocate = { "CharacterModels::relocate", Cdecl, { { 0x000B5E10 }, "8B 57 1C 8B 4F 2C 8B 47 30 53 8B 5F 24 55 8B 6F 20 56 8B 77 28 03 D7" } };
    constinit decltype(CharacterModels::TypeKeys) CharacterModels::TypeKeys = { "CharacterModels::typeKeys", 0x00288A10 };
    constinit decltype(MissionObjects::FindOrder) MissionObjects::FindOrder = { "MissionObjects::findOrder", Stdcall, { { 0x001BA9B0 }, "53 55 56 8B 70 7C 33 C9 85 F6 57 7E 23 8B 58 3C" } };
    /// @note Calls vtable +8 of each of the links with the instigator.
    constinit decltype(ScriptObject::FireLinks) ScriptObject::FireLinks = { "ScriptObject::fireLinks", Stdcall, { { 0x001B48A0 }, "57 8B F9 8A 47 14 84 C0 74 2B 56 33 F6 84 C0 76 23 53" } };
    /// @note Read by the brains' updates; their brains from +0x2B00, 0x1FE0 apart.
    constinit decltype(AIManager::Current) AIManager::Current = { "AIManager::current", 0x002D1988 };
    /// @note mov esi, ecx; sets Remove at +0x1FD0.
    constinit GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<AIBrain>>)>::Resolved AIBrain::Think = { "AIBrain::think", Cdecl, { 0x001E5F70, "56 8B F1 8B C6 E8 ? ? ? ? 8B 86" } };
    /// @note Ret 0xC.
    constinit GFunction<std::int32_t(GPointer<std::array<TargetRecord, 3>>, std::int32_t, std::uint32_t)>::Resolved AIBrain::Remember = { "AIBrain::remember", Stdcall, { 0x001A7930, "55 8B EC 83 E4 F0 83 EC 74 F3 0F 10 05 ? ? ? ? 53" } };
    /// @note Reads the targets' list at [ebp+8] and writes the score at [edi+0xC]; ret 4.
    constinit GFunction<void(InRegister<bjit::guest::Register::EDI, GPointer<TargetRecord>>, GPointer<std::array<TargetRecord, 3>>)>::Resolved TargetRecord::ScoreTargets = { "TargetRecord::score", Stdcall, { 0x00193CF0, "55 8B EC 83 E4 F0 83 EC 48 8B 45 08 8B" } };

    /// @note The weapons' construction reads its table at [[0x2D12D0]] (0x1CA030).
    constinit decltype(WeaponDatabase::Current) WeaponDatabase::Current = { "WeaponDatabase::current", 0x002D12D0 };
    /// @note Compares the two words at +0 and +4 of each 0x20-byte definition; or al, 0xFF where none.
    constinit GFunction<std::int8_t(InRegister<bjit::guest::Register::ECX, GPointer<WeaponDatabase>>, std::uint64_t)>::Resolved WeaponDatabase::Find = { "WeaponDatabase::find", Stdcall, { 0x00014090, "8B 11 53 55 56 0F" } };
    /// @note Looks for a zero in the pool's occupancy at [edi+8], instances at [edi+4], 0x110 apart.
    constinit GFunction<GPointer<WeaponInstance>(InRegister<bjit::guest::Register::EDI, GPointer<WeaponDatabase>>, GPointer<Character>, std::uint32_t, std::uint32_t)>::Resolved WeaponDatabase::Create = { "WeaponDatabase::create", Stdcall, { 0x001CEE10, "8B 4F 08 8A 11 53 8B 5C 24 08" } };
    /// @note Frees the fire modes at [ebx+0xF4] and [ebx+0xF8], then clears them and the owner at [ebx+0xF0]
    ///       (0x1C2AD6).
    constinit GFunction<bool(InRegister<bjit::guest::Register::EBX, GPointer<WeaponInstance>>)>::Resolved WeaponInstance::Release = { "WeaponInstance::release", Cdecl, { 0x001C2A30, "8B 93 F4 00 00 00 55" } };
    /// @note Stores the owner at [esi+0xF0] and the number at [esi], the definition at +0xE8 and its optics at
    ///       +0xEC (0x1C9FA9 to 0x1CA054).
    constinit GFunction<bool(InRegister<bjit::guest::Register::EAX, std::uint32_t>, InRegister<bjit::guest::Register::ECX, GPointer<Character>>, InRegister<bjit::guest::Register::EDX, GPointer<WeaponInstance>>, std::uint32_t)>::Resolved WeaponInstance::Initialize = { "WeaponInstance::initialize", Stdcall, { 0x001C9FA0, "0F 57 C0 53 33 DB 56 8B" } };
    /// @note Nothing calls it; its code is also inlined in the take (0x1E2AC2) and the respawn (0x1DF038).
    constinit GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<WeaponInstance>>, InRegister<bjit::guest::Register::ECX, std::uint32_t>)>::Resolved WeaponInstance::SetRounds = { "WeaponInstance::setRounds", Cdecl, { 0x001BB0A0, "66 85 C9 8B 90 F4 00 00 00 66 89 4A 18 75 21 8B" } };

    /// @note Ret 4; the player's from 0x13C02A; calls each item's draw at 0x2139D.
    constinit GFunction<void(std::uint32_t)>::Resolved HUDList::Draw = { "HUDList::draw", Stdcall, { 0x000DA4B0, "53 55 56 57 8B F9 8B F0 E8 ? ? ? ? BB 40 00 00 00 33 ED" } };

    /// @note (placement, run): into the positions at 0x2EDB00 and the coordinates at 0x2EEAE0, which the HUD
    ///       keeps for the line's shadow and its face.
    constinit GFunction<std::int32_t(std::uint32_t, std::uint32_t)>::Resolved Pickups::LayOutLine = { "Pickups::layOutLine", Cdecl, { 0x0012C6F0, "55 8B EC 81 EC B4 00 00 00 8B 4D 0C 8B 51 04 53 56 33 F6 66 8B 32" } };

    /// @note sub esp, 0x118; push ebp; mov ebp, [esp+0x120]; mov eax, [ebp+0x2C0].
    constinit GFunction<void(std::uint32_t)>::Resolved SoundStreams::Service = { "SoundStreams::service", Stdcall, { 0x00147900, "81 EC 18 01 00 00 55 8B AC 24 20 01 00 00 8B 85 C0 02 00 00" } };

    constinit GPointer<void>::Resolved Movie::Load = { "Movie::load", { 0x000D3620, "83 EC 10 53 56 8B F0 8B 47 48 48" }, SymbolKind::Function };
    constinit GPointer<void>::Resolved MoviePlayer::PreparePath = { "MoviePlayer::preparePath", { 0x001F3630, "57 8D 46 44 68 ? ? ? ? 50 E8" }, SymbolKind::Function };
    constinit GPointer<void>::Resolved MovieStream::Open = { "MovieStream::open", { 0x0023EC4D, "55 8B EC 83 EC 20 53 56 57" }, SymbolKind::Function };

    constinit GFunction<void(std::uint32_t, bjit::guest::Address)>::Resolved D3DDevice::SetTexture = { "D3DDevice::SetTexture", Stdcall, { 0x0026B370, "83 EC 08 53 8B 5C 24 10 55 8B 2D ? ? ? ? 57" } };

    /// @note Reads the world at World::Current; while its loader works, Sleep(16) or Sleep(6) (0x1F9183,
    ///       0x1F9190), and otherwise Sleep(1) on every third call (0x1F9195 to the ret 4).
    constinit GFunction<bool(GPointer<World>)>::Resolved World::Load = { "World::load", Stdcall, { 0x001EDC90, "81 EC 38 02 00 00 53 55 8B AC 24 44 02 00 00" } };
    constinit GFunction<void(std::uint32_t)>::Resolved World::WaitForLoader = { "World::waitForLoader", Stdcall, { 0x001F9130, "8B 0D ? ? ? ? 85 C9 74 5B 83 B9" } };

    /// @note push ecx; push ebx; push ebp; mov ebp, [esp+0x10]. Returns with ret 0x20.
    constinit decltype(WeaponInstance::Melee) WeaponInstance::Melee = { "WeaponInstance::melee", Stdcall, { { 0x001E2D80 }, "55 8B EC 83 E4 F0 81 EC AC 00 00 00 8B 86 F0 00 00 00 83 B8 C4 00 00 00 02" } };
    constinit GFunction<void(GPointer<WeaponInstance>, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t)>::Resolved WeaponInstance::UpdateFire = { "WeaponInstance::updateFire", Stdcall, { 0x001EEFD0, "51 53 55 8B 6C 24 10 8A D8 8B 85 F0" } };
    /// @note sub esp, 8; push ebp; mov ebp, [esp+0x10]. Returns with ret 4.
    constinit GFunction<void(GPointer<AnimationController>)>::Resolved AnimationController::Update = { "AnimationController::update", Stdcall, { 0x0017B130, "83 EC 08 55 8B 6C 24 10 33 C0 8B CD" } };

    /// @note Thiscall, ret 4: the string with the ID in the language tables at +0xCE8, of which there are 11;
    ///       null while the table is not loaded (the byte at 0x2F3B0E).
    constinit GFunction<GPointer<const char>(InRegister<bjit::guest::Register::ECX, bjit::guest::Address>, std::uint32_t)>::Resolved StringTable::Lookup = { "StringTable::lookup", Stdcall, { 0x001F3A80, "A0 ? ? ? ? 84 C0 53 8B 5C 24 08 75 06 33 C0 5B C2 04 00 56 57 8B F1" } };

    /// @note Makes an AptString of each argument and pushes them on the interpreter's stack, then strcpy's the
    ///       result.
    constinit GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<const char>>, GPointer<const char>, GPointer<char>, std::int32_t, ...)>::Resolved AptCallFunction = { "AptCallFunction", { 0x00101420, "81 EC 94 00 00 00 85 C0 53 56 57 74" } };
    /// @note Which Castaway's Apt no longer has: pushes its arguments on the interpreter's stack as they are,
    ///       each AddRef'd (0x10130A).
    constinit GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<const char>>, GPointer<const char>, GPointer<char>, std::int32_t, ...)>::Resolved AptCallFunctionWithValues = { "AptCallFunctionWithValues", { 0x00101260, "81 EC 88 00 00 00 85 C0 53 55 56 57 74 ? 50 8D 5C 24 14 E8" } };
    /// @note Which Castaway's Apt no longer has: through SetVariable (0x101881).
    constinit GFunction<void(GPointer<const char>, GPointer<const char>)>::Resolved AptSetVariable = { "AptSetVariable", Cdecl, { 0x00101790, "51 53 56 8B 35 ? ? ? ? 33 DB 3B F3 57 0F 84" } };
    /// @note Walks gpPool's levels.
    constinit GFunction<GPointer<foundry::apt::CIH>(InRegister<bjit::guest::Register::EAX, std::uint32_t>)>::Resolved AptGetAnimationAtLevel = { "AptGetAnimationAtLevel", Cdecl, { 0x000F3E20, "57 8B F8 A1 ? ? ? ? 85 C0 0F 84" } };
    /// @note The front end calls it each update at 0x124625.
    constinit GFunction<void(std::uint32_t)>::Resolved AptAdvance = { "AptAdvance", Cdecl, { 0x00112520, "55 8B EC 83 E4 F8 81 EC 84 01 00 00 53 56 57 33 C0 B9 60 00 00 00" } };
    /// @note Thiscall, ret 8; the front end calls it at 0x121EC1.
    constinit GFunction<void(std::uint32_t, std::uint32_t)>::Resolved AptDisplay = { "AptDisplay", Stdcall, { 0x0010B400, "81 EC 84 00 00 00 8B 01 8B 08 A0 ? ? ? ? 55 56 33 F6" } };

    /// @note mov eax, the version text at 0x2942E4.
    constinit GFunction<GPointer<const char>()>::Resolved AptGetVersion = { "AptGetVersion", Cdecl, { 0x000E1EF0, "B8 ? ? ? ? C3 CC CC CC CC CC CC CC CC CC CC 56 C6" } };
    /// @note Copies the 0x3C bytes of AptInitParmsT to 0x2AEA3C and keeps &gAptFuncs at 0x2F4304.
    constinit GPointer<void>::Resolved AptInitialize = { "AptInitialize", { 0x0010CA20, "83 EC 3C 53 55 8B 6C 24 48 8D" }, SymbolKind::Function };
    constinit GPointer<void>::Resolved AptShutdown = { "AptShutdown", { 0x0010D420, "A1 ? ? ? ? 55 33 ED 3B C5 56 C6" }, SymbolKind::Function };
    /// @note The front end passes 0x8000, 0x2000, 0x8000 and 0x2000 (0x12203C).
    constinit GPointer<void>::Resolved AptAllocatorInitialize = { "AptAllocatorInitialize", { 0x000E62A0, "56 E8 ? ? ? ? 6A 20" }, SymbolKind::Function };
    constinit GPointer<void>::Resolved AptAllocatorShutdown = { "AptAllocatorShutdown", { 0x000E6220, "53 8B 1D ? ? ? ? 8B 43" }, SymbolKind::Function };
    /// @note pfnLoadAnimation (0x121C30) calls it.
    constinit GPointer<void>::Resolved AptCompleteAnimationAsyncLoad = { "AptCompleteAnimationAsyncLoad", { 0x0010BB30, "85 FF 53 55 8B 6C" }, SymbolKind::Function };
    /// @note 21 callers; the level unload at 0x122280 loads "Empty".
    constinit GPointer<void>::Resolved aptLoadMovie = { "aptLoadMovie", { 0x00110760, "51 53 56 50 8D 5C 24 0C E8 ? ? ? ? 8B 74 24 08 51" }, SymbolKind::Function };
    /// @note Its callers pass "Main._currentframe", "%s._visible" and "%s.%s".
    constinit GPointer<void>::Resolved aptGetVariable = { "aptGetVariable", { 0x00101720, "51 53 56 50 8D 5C 24 0C E8 ? ? ? ? 6A" }, SymbolKind::Function };

    /// @note StartLevel compares its entries' Unlocked through 0x2D0D9E (0x124D2E); the image applies to it with
    ///       EDX = 0x2D0D80 (0x1FB3A9).
    constinit decltype(CampaignProgress::Live) CampaignProgress::Live = { "CampaignProgress::live", 0x002D0D80 };
    /// @note movsx through 0x28AF7C to 0x28AF7F by difficulty and mission (0x11C4E3).
    constinit decltype(Completion::Weights) Completion::Weights = { "Completion::weights", 0x0028AF7C };
    /// @note mulss with the completion's sum (0x11C570).
    constinit decltype(Completion::RankScale) Completion::RankScale = { "Completion::rankScale", 0x0028B51C };
    /// @note Copies the position into the sound with movaps once it has a definition (0x13FC23 to 0x13FC33).
    constinit decltype(WeaponSound::Fire) WeaponSound::Fire = { "WeaponSound::fire", Stdcall, { 0x0013FC20, "55 8B EC 8B 48 58 83 E4 F0 85 C9 74 ? 8B 4D 08 0F 28 01 0F 29 40 10" } };
    /// @note Switches on the phase: below Started nothing, through Looping the loop's end, then the tail.
    constinit decltype(WeaponSound::Update) WeaponSound::Update = { "WeaponSound::update", Stdcall, { 0x0013FC90, "8B 48 5C 83 F9 03 0F 8C ? ? ? ? 83 F9 04 7E ?" } };
    /// @note Refuses a request once the player's count reaches 0x40, then copies it in 0x50-byte steps.
    constinit decltype(ImpactSound::Queue) ImpactSound::Queue = { "ImpactSound::queue", Stdcall, { 0x0013FF80, "55 8B EC 83 E4 F0 83 EC 0C 8B 82 10 24 00 00 83 F8 40 56 73 ? 8B 31" } };
    /// @note Skips the sounds already silent (0x1459EA) and keeps the sample's index at +0x40 (0x145A24).
    constinit decltype(ImpactSound::Resolve) ImpactSound::Resolve = { "ImpactSound::resolve", Stdcall, { 0x001459D0, "8B 87 10 24 00 00 83 EC 20 53 33 DB 85 C0 76 ? 56 8D B7 14 01 00 00 80 3E 00" } };
    /// @note Gathers which of the player's 0x80 slots are clear (+0x14E8, 0x1C-byte steps) before reading the queue.
    constinit decltype(ImpactSound::Play) ImpactSound::Play = { "ImpactSound::play", Stdcall, { 0x0014E790, "81 EC 90 00 00 00 53 33 DB 55 33 ED C6 44 24 0B 00 89 5C 24 0C 33 C0 8D 8E E8 14 00 00" } };
    /// @note Reads the position from the stack (0x1427A1), unlike Request, and keeps the rank at +0x1DE4.
    constinit decltype(ExplosionSound::Announce) ExplosionSound::Announce = {
        "ExplosionSound::announce", Stdcall, { 0x00142780, "55 8B EC 83 E4 F0 83 EC 20 83 F9 06 0F 84 ? ? ? ? A1 ? ? ? ? 8B 80 80 D3 00 00 0F 28 48 40 8B 45 08 0F 28 00" }
    };
    /// @note Reads the position from ESI (0x142851) and keeps the rank at +0x1DE0 and the position at +0x1DD0.
    constinit decltype(ExplosionSound::Request) ExplosionSound::Request = {
        "ExplosionSound::request", Stdcall, { 0x00142830, "55 8B EC 83 E4 F0 83 EC 20 83 F9 06 0F 84 ? ? ? ? A1 ? ? ? ? 8B 80 80 D3 00 00 0F 28 48 40 0F 28 06" }
    };
    /// @note Returns at once unless the frame asked for an explosion (+0x1E56), then checks the announcement (+0x1E57).
    constinit decltype(ExplosionSound::Start) ExplosionSound::Start = { "ExplosionSound::start", Stdcall, { 0x0014CF20, "55 8B 6C 24 08 8A 85 56 1E 00 00 84 C0 0F 84 ? ? ? ? 80 BD 57 1E 00 00 01" } };
    /// @note Finds a free part of 16 (+0x400, 0x30-byte steps) and adds the delay to the level's time (0x13E9AE).
    constinit decltype(ExplosionSound::Schedule) ExplosionSound::Schedule = {
        "ExplosionSound::schedule", Stdcall, { 0x0013E970, "55 8B EC 83 E4 F0 83 EC 0C A1 ? ? ? ? F3 0F 10 40 20 56 33 C0 8D 8A 00 04 00 00" }
    };
    /// @note Finds the EXPBASS sound by its key (0x14DF29) before filling a one-shot request.
    constinit decltype(ExplosionSound::Bass) ExplosionSound::Bass = {
        "ExplosionSound::bass", Stdcall, { 0x0014DF10, "55 8B EC 83 E4 F0 81 EC C8 00 00 00 0F 57 C0 56 57 8B 3D ? ? ? ? 6A 00 68 ? ? ? ? 8D 47 08 50" }
    };
    /// @note Returns at once for a loudness of zero or less (0x195454), then passes EBX, ESI and EDI to its helpers.
    constinit decltype(Hearing::Register) Hearing::Register = {
        "Hearing::register", Stdcall, { 0x00195450, "51 0F 57 C0 0F 2F 44 24 08 55 8B 6C 24 10 73 ? 8B 44 24 0C 55 50 53 8B D7 8B CE E8" }
    };
    /// @note Compares the shooter's controller type with 2 before anything else (0x1DBD6A).
    constinit decltype(FireMode::Fire) FireMode::Fire = {
        "FireMode::fire", Stdcall, { 0x001DBD50, "55 8B EC 83 E4 F0 81 EC E4 02 00 00 53 8B 5D 08 56 8B 73 04 8B 86 F0 00 00 00 83 B8 C4 00 00 00 02" }
    };
    /// @note The four-way scan of occupancy bytes ends at 0x13D6F1.
    constinit decltype(AmbientPlayer::Register) AmbientPlayer::Register = {
        "AmbientPlayer::register", Stdcall, { 0x0013D6C0, "33 C0 8A 94 01 80 18 00 00 84 D2 74 36 8A 94 08 81 18 00 00 84 D2 74 20" }
    };
    /// @note Same 0x60-byte step and virtual stop at +8 as the unit cleanup at 0x1EB3A0.
    constinit decltype(AmbientPlayer::Reset) AmbientPlayer::Reset = {
        "AmbientPlayer::reset", Stdcall, { 0x0013D730, "55 8B 6C 24 08 56 57 33 FF 8D B5 84 00 00 00 90 C6 84 2F 80 18 00 00" }
    };
    /// @note Copies both ends with movaps before working out the closest approach (0x151479).
    constinit decltype(PassBySound::BulletBy) PassBySound::BulletBy = {
        "PassBySound::bulletBy", Stdcall, { 0x00151470, "55 8B EC 83 E4 F0 83 EC 60 0F 28 00 0F 28 09 0F 29 44 24 40 0F 29 4C 24 30 0F 5C C8" }
    };
    /// @note Registered with its name by the tuning (0x144A6B onwards); the bullet-by pushes it three times (0x14DEC2).
    constinit decltype(PassBySound::FrontGain) PassBySound::FrontGain = { "PassBySound::frontGain", 0x002F3CB8 };
    /// @note Pushed once by the bullet-by (0x14DEBC).
    constinit decltype(PassBySound::LFEGain) PassBySound::LFEGain = { "PassBySound::lfeGain", 0x002AB3AC };
    /// @note Pushed twice by the bullet-by (0x14DEB5).
    constinit decltype(PassBySound::SurroundGain) PassBySound::SurroundGain = { "PassBySound::surroundGain", 0x002AB3B0 };
    /// @note Read as a byte and pushed zero-extended by the bullet-by (0x14DEAE).
    constinit decltype(PassBySound::OverridePan) PassBySound::OverridePan = { "PassBySound::overridePan", 0x002AB3B4 };
    /// @note Reads the pool's count at +0x240 and steps its slots from +0x4 by 0xC (0xBAA01, 0xBAA18).
    constinit decltype(SoundChannelPool::Acquire) SoundChannelPool::Acquire = {
        "SoundChannelPool::acquire", Cdecl, { 0x000BAA00, "53 8B 98 40 02 00 00 55 56 57 33 FF 33 F6 33 ED 85 DB 0F 8E ? ? ? ? 8D 50 04" }
    };
    /// @note Reads the pool's count at +0x240 and steps its slots from +0x4 by 0xC, as Acquire (0xBAB25, 0xBAB33).
    constinit decltype(SoundChannelPool::Update) SoundChannelPool::Update = {
        "SoundChannelPool::update", Stdcall, { 0x000BAB20, "55 8B 6C 24 08 8B 85 40 02 00 00 57 33 FF 85 C0 7E ? 56 8D 75 04" }
    };
    /// @note Play reads its sample (0xBC89F), gain (0xBC8C9) and distances (0xBC9A9, 0xBC9DE) here.
    constinit decltype(PlayRequest::Defaults) PlayRequest::Defaults = { "PlayRequest::defaults", 0x005652D0 };
    /// @note Hands the request in ESI and the culler in EDI to its check before anything else (0xBC873).
    constinit decltype(SoundChannel::Play) SoundChannel::Play = {
        "SoundChannel::play", Stdcall, { 0x000BC860, "83 EC 0C 53 8B 5C 24 18 55 8B 6C 24 18 56 57 8B F8 8B F3 E8 ? ? ? ? 84 C0 75 0A" }
    };
    /// @note Stores each gain through the channel's gains at +0x3C by the bin index at +0x44 onwards (0xB7EBB).
    constinit decltype(SoundChannel::SetSpeakerGains) SoundChannel::SetSpeakerGains = {
        "SoundChannel::setSpeakerGains", Stdcall, { 0x000B7EB0, "8A 46 32 84 C0 0F 84 ? ? ? ? 8B 44 24 04 0F B6 4E 44 8B 56 3C 50 51 52 E8" }
    };
    /// @note The bank's samples point at it (0x28C518 holds 0x13AE0, which reads the wave's flags).
    constinit decltype(SoundSample::Table) SoundSample::Table = { "SoundSample::table", 0x0028C518 };
    /// @note Called at 0x145828 for each of a voice's samples, ret 4 at 0xBB27A.
    constinit decltype(SoundDictionary::Search) SoundDictionary::Search = { "SoundDictionary::search", Stdcall, { { 0x000BB1A0 }, "83 EC 0C 8B 8E 30 10 00 00 85 C9 55 57 C7 44 24 08" } };
    /// @note Reads the world's level data at +0x5B30 and picks a voice at 0x13D530, ret 0x14 at 0x13FD91.
    constinit decltype(GunSoundTable::Find) GunSoundTable::Find = { "GunSoundTable::find", Stdcall, { { 0x0013FD40 }, "A1 ? ? ? ? 8B 88 30 5B 00 00 8B 51 08 53 56 33 C0 85 D2" } };
    /// @note The GUID BLACK's PCM waves point at (0x1413C3); ADPCM's is at 0x286180.
    constinit decltype(WaveFormat::PCM) WaveFormat::PCM = { "WaveFormat::pcm", 0x00286150 };
    /// @note The fourth nonzero codec index in the driver's GUID table, used in first-person weapon banks.
    constinit decltype(WaveFormat::ADPCM) WaveFormat::ADPCM = { "WaveFormat::adpcm", 0x00286180 };
    /// @note Takes a voice from the free list and returns a ticket even when starting the voice failed.
    constinit decltype(SoundQueue::Submit) SoundQueue::Submit = {
        "SoundQueue::submit", Stdcall, { 0x000BD490, "8B 86 20 20 00 00 53 8B 5C 24 08 55 57 33 FF 85 C0 76 15 48 89 86 20 20 00 00" }
    };
    /// @note Passes its arguments on to the driver's creation with the Xbox's wave driver, 0x2C2C38, first.
    constinit decltype(Wave::Create) Wave::Create = {
        "Wave::create", Cdecl, { 0x0008CE30, "8B 44 24 14 8B 4C 24 10 8B 54 24 0C 50 8B 44 24 0C 51 8B 4C 24 0C 52 50 51 68 ? ? ? ? E8 ? ? ? ? 83 C4 18 C3" }
    };
    /// @note Calls the driver's free through the wave's +0xC first (0x7EDB5).
    constinit decltype(Wave::Destroy) Wave::Destroy = {
        "Wave::destroy", Cdecl, { 0x0007EDB0, "56 8B 74 24 08 8B 46 0C 8B 40 10 85 C0 74 06 56 FF D0 83 C4 04 8D 4E 10 51 E8" }
    };
    /// @note A byte the size query tests (0xB7610) and the allocation clears (0xB7642).
    constinit decltype(WavePlacement::Preset) WavePlacement::Preset = { "WavePlacement::preset", 0x002F3A50 };
    /// @note What the allocation returns (0xB764C).
    constinit decltype(WavePlacement::Location) WavePlacement::Location = { "WavePlacement::location", 0x002F3A4C };
    /// @note What the size query returns while Preset is set (0xB7615).
    constinit decltype(WavePlacement::Size) WavePlacement::Size = { "WavePlacement::size", 0x002F3A54 };
    /// @note Branches on the partition in ECX: zero for the resident, one for the level's, null for others (0xBA1C0).
    constinit decltype(SoundArena::Allocate) SoundArena::Allocate = {
        "SoundArena::allocate", Cdecl, { 0x000BA1C0, "83 E9 00 56 8B F2 74 2F 49 75 4A 8B 50 4C 8B 48 48 8D 4C 11 FF" }
    };
    /// @note Reads the sound system and checks the mode in ECX for 1 and 2 before anything else (0x13EF11).
    constinit decltype(SoundOutput::Configure) SoundOutput::Configure = {
        "SoundOutput::configure", Stdcall, { 0x0013EF10, "53 8B 1D ? ? ? ? 55 33 ED 3B CD 56 7E 5A 83 F9 02 7F 55 89 2D" }
    };

    std::span<foundry::detail::ResolvedAddress* const> GetSymbols() noexcept
    {
        static constinit const auto Symbols = std::to_array<foundry::detail::ResolvedAddress*>({
            &Allocator::Malloc,
            &CampaignProgress::Live,
            &Completion::Weights,
            &Completion::RankScale,
            &WeaponSound::Fire,
            &WeaponSound::Update,
            &ImpactSound::Queue,
            &ImpactSound::Resolve,
            &ImpactSound::Play,
            &ExplosionSound::Announce,
            &ExplosionSound::Request,
            &ExplosionSound::Start,
            &ExplosionSound::Schedule,
            &ExplosionSound::Bass,
            &Hearing::Register,
            &FireMode::Fire,
            &AmbientPlayer::Register,
            &AmbientPlayer::Reset,
            &PassBySound::BulletBy,
            &PassBySound::FrontGain,
            &PassBySound::LFEGain,
            &PassBySound::SurroundGain,
            &PassBySound::OverridePan,
            &SoundChannelPool::Acquire,
            &SoundChannelPool::Update,
            &PlayRequest::Defaults,
            &SoundChannel::Play,
            &SoundChannel::SetSpeakerGains,
            &SoundSample::Table,
            &SoundDictionary::Search,
            &GunSoundTable::Find,
            &WaveFormat::PCM,
            &WaveFormat::ADPCM,
            &SoundQueue::Submit,
            &Wave::Create,
            &Wave::Destroy,
            &WavePlacement::Preset,
            &WavePlacement::Location,
            &WavePlacement::Size,
            &SoundArena::Allocate,
            &SoundOutput::Configure,
            &Allocator::Realloc,
            &Allocator::Free,
            &Allocator::Reserve,
            &ProcessHeap::Current,
            &FrontEnd::Draw,
            &FrontEnd::RebuildText,
            &FrontEnd::PlaySound,
            &FrontEnd::SoundNames,
            &FrontEnd::LoadSound,
            &FrontEnd::StartApt,
            &FrontEnd::StopApt,
            &FrontEnd::RegisterNative,
            &FrontEnd::StartBootCheckProfile,
            &FrontEnd::StartAutosaveSettings,
            &FrontEnd::ListenForPlayer,
            &FrontEnd::BindVariable,
            &FrontEnd::FindMovie,
            &FrontEnd::RememberPage,
            &FrontEndState::Enter,
            &FrontEndState::Update,
            &FrontEndState::Leave,
            &Draw2D::Begin,
            &Draw2D::Restore,
            &Draw2D::SetAddressing,
            &Draw2D::SetFiltering,
            &Draw2D::SetBlend,
            &Draw2D::SetPrimitive,
            &Draw2D::Text,
            &Draw2D::End,
            &RenderWareState::Open,
            &RenderWareState::SetVertexProgram,
            &RenderWareState::SetPixelProgram,
            &Draw2D::ApplyMaterial,
            &Draw2D::SolidRectangle,
            &Draw2D::Clip,
            &Batch2D::Flush,
            &Batch2D::SolidRectangles,
            &Batch2D::TexturedStrip,
            &Batch2D::TexturedRectangles,
            &HUDList::Draw,
            &Pickups::LayOutLine,
            &SoundStreams::Service,
            &Movie::Load,
            &MoviePlayer::PreparePath,
            &MovieStream::Open,
            &D3DDevice::SetTexture,
            &DrawPalette::Select,
            &World::WaitForLoader,
            &MissionEnding::Update,
            &World::Load,
            &LevelMemory::Instance,
            &LevelMemory::Reset,
            &Resources::ForgetArena,
            &PhysicsGroup::Construct,
            &World::Unlink,
            &World::Unload,
            &UnitGrass::Draw,
            &UnitGrass::Collect,
            &GrassField::Submit,
            &GrassField::Brightness,
            &UnitSlot::ConstructProps,
            &UnitSlot::Release,
            &UnitSlot::Activate,
            &UnitSlot::Deactivate,
            &UnitSlot::ResetScript,
            &UnitProp::RegisterPhysics,
            &UnitProp::Attach,
            &UnitProp::Detach,
            &CompactProp::Construct,
            &CompactProp::Methods,
            &CompoundProp::Construct,
            &CompoundProp::Methods,
            &WorldHit::Trace,
            &World::ActivateNext,
            &World::Advance,
            &ModelBundle::Relocate,
            &Resources::FindModel,
            &Resources::FindTexture,
            &ModelDictionary::RelocateModels,
            &LookController::Message,
            &LookController::Enter,
            &LookController::ReadInput,
            &DeathController::Update,
            &GameState::Fail,
            &GameState::Complete,
            &Mission::Continue,
            &CasingList::Draw,
            &SceneEffects::Draw,
            &CameraBlur::Update,
            &CameraBlur::Draw,
            &EffectQuad::Initialize,
            &EffectQuad::ReflectionName,
            &EffectQuad::Illuminated,
            &EffectQuad::Draw,
            &SceneEffects::Current,
            &SceneEffects::Neutral,
            &UnitEffects::Detach,
            &MissionScore::RecordKill,
            &WeaponDatabase::NoiseWeapons,
            &WeaponDatabase::NoiseClasses,
            &Character::Submit,
            &ProjectilePool::Current,
            &ProjectilePool::FireGrenade,
            &ProjectilePool::ThrowGrenade,
            &ProjectilePool::FireRocket,
            &ProjectilePool::DetonateGrenade,
            &ProjectilePool::RemoveRocket,
            &Projectile::UpdateGrenade,
            &Projectile::UpdateRocket,
            &Projectile::LaunchRocket,
            &Character::Strike,
            &Character::QueueBlast,
            &Character::Blast,
            &Character::Impact,
            &Character::PlayerImpact,
            &Character::Crush,
            &CompactProp::Damage,
            &CompoundProp::Damage,
            &AreaTrigger::Methods,
            &PropAction::Methods,
            &PropAction::Trigger,
            &SceneAction::Type31,
            &SceneAction::Type32,
            &AreaTrigger::Unit,
            &AreaTrigger::Crosses,
            &AreaTrigger::Test,
            &Game::ResumeStreaming,
            &WeaponRig::SelectDetail,
            &WeaponRig::UpdateAttachments,
            &WeaponRig::Request,
            &AIManager::ReportShot,
            &Glass::Draw,
            &LightVolume::Draw,
            &Tracers::Initialize,
            &Tracers::Primary,
            &Tracers::Secondary,
            &Tracers::Laser,
            &Tracers::Build,
            &Tracers::Advance,
            &Tracers::Draw,
            &Tracers::Add,
            &FireEffects::Emit,
            &WeaponSound::Bind,
            &Mission::Quit,
            &Mission::QuitFailed,
            &AIBrain::Construct,
            &AIBrain::Initialize,
            &Objective::Advance,
            &ObjectiveAction::Trigger,
            &MissionScore::Current,
            &Pickup::Update,
            &PickupManager::Remove,
            &Pickup::Refresh,
            &PickupManager::Drop,
            &PickupManager::Spawn,
            &PickupManager::DropWeapon,
            &PickupManager::Current,
            &PickupManager::Reset,
            &PickupManager::Clear,
            &PickupManager::Initialize,
            &ProfileManager::Current,
            &ProfileManager::Sign,
            &ProfileManager::Verify,
            &WeaponInstance::Melee,
            &WeaponInstance::UpdateFire,
            &AnimationController::Update,
            &WeaponInstance::Release,
            &WeaponInstance::Initialize,
            &WeaponInstance::SetRounds,
            &WeaponDatabase::Find,
            &WeaponDatabase::Create,
            &Character::Place,
            &Character::SetWeaponModel,
            &Character::TakeHealthPack,
            &Character::UseHealthPack,
            &Character::SetUpPlayer,
            &Inventory::SetSlots,
            &Inventory::CanTake,
            &Inventory::BeginTake,
            &Inventory::AddAmmo,
            &Inventory::TakeAmmo,
            &Inventory::ResetAmmo,
            &Inventory::Take,
            &Loadout::Save,
            &Loadout::SetDefault,
            &Character::RefreshCollider,
            &Character::SetPosition,
            &Character::TakeDamage,
            &Character::Die,
            &FormationMember::Destination,
            &AINavigation::CanStep,
            &AINavigation::Step,
            &AIBrain::Animate,
            &AIBrain::Perceive,
            &ThreatList::Nearest,
            &ThreatList::Gather,
            &CharacterList::Insert,
            &Soldier::Initialize,
            &SoldierRig::Initialize,
            &AnimationStorage::Current,
            &BehaviourGroup::Construct,
            &BehaviourGroup::Release,
            &BehaviourGroup::Initialize,
            &CharacterPool::Create,
            &CharacterPool::MakeRoom,
            &CharacterPool::Release,
            &CharacterPool::ReleaseUnit,
            &CharacterSpawn::Spawn,
            &Bullet::Step,
            &BulletPool::Update,
            &BulletPool::Spawn,
            &CompactProp::Change,
            &CompoundProp::Change,
            &CharacterSpawn::Create,
            &CharacterSpawn::Enlist,
            &CharacterSpawn::Initialize,
            &CharacterSpawn::Update,
            &CharacterSpawn::Methods,
            &HoldOrder::Methods,
            &MissionObjects::Update,
            &MissionObjects::UpdateContinuous,
            &MissionObjects::ClearTarget,
            &MissionObjects::FindTarget,
            &MissionObjects::FindArea,
            &UnitAction::Type27,
            &UnitAction::Type39,
            &UnitAction::Type40,
            &UnitAction::Type41,
            &UnitAction::Type42,
            &CharacterModels::Relocate,
            &CharacterModels::TypeKeys,
            &MissionObjects::FindOrder,
            &ScriptObject::FireLinks,
            &AIBrain::Think,
            &AIBrain::Remember,
            &TargetRecord::ScoreTargets,
            &GameCamera::Update,
            &DrawList::Draw,
            &StringTable::Lookup,
            &foundry::apt::ActionInterpreter::SetVariable,
            &foundry::apt::ActionInterpreter::GetVariable,
            &foundry::apt::String::Create,
            &foundry::apt::AnimationPool::RunActions,
            &foundry::apt::CIH::MeasureBounds,
            &Kernel::MmAllocateContiguousMemory,
            &AptCallFunction,
            &AptCallFunctionWithValues,
            &AptSetVariable,
            &AptGetAnimationAtLevel,
            &AptAdvance,
            &AptDisplay,
            &AptGetVersion,
            &AptInitialize,
            &AptShutdown,
            &AptAllocatorInitialize,
            &AptAllocatorShutdown,
            &AptCompleteAnimationAsyncLoad,
            &aptLoadMovie,
            &aptGetVariable,
            &Game::Current,
            &Game::FontNamed,
            &World::Current,
            &GameTimer::Frame,
            &GameTimer::RetailStep,
            &Random::Particles,
            &Random::Weapons,
            &ProcessHeap::Current,
            &PhysicsAssembly::Construct,
            &PhysicsAssembly::Wake,
            &PhysicsWorld::PrepareContacts,
            &PhysicsWorld::PrepareJoints,
            &PhysicsWorld::Integrate,
            &PhysicsWorld::SolveContacts,
            &PhysicsWorld::SolveJoints,
            &PhysicsWorld::SolveCombined,
            &PhysicsLimits::Defaults,
            &PhysicsSolver::MeasureSolver,
            &PhysicsSolver::MeasurePairs,
            &PhysicsSolver::Construct,
            &PhysicsSolver::ConstructPairs,
            &PhysicsSolver::BindPairs,
            &PhysicsSolver::Attach,
            &PhysicsSolver::Detach,
            &ShapeMethods::Box,
            &PhysicsSystem::BodyOwners,
            &PhysicsSystem::BeginMission,
            &PhysicsSystem::RegisterCharacter,
            &PhysicsSystem::FindCollider,
            &PhysicsSystem::RemoveProp,
            &PhysicsSystem::RemoveCharacter,
            &PhysicsSystem::Current,
            &WeaponDatabase::Current,
            &Inventory::Limits,
            &MissionObjects::Current,
            &Character::DeathManager,
            &CharacterPool::Current,
            &AIManager::Current,
            &RenderCamera::Begin,
            &CameraState::Select,
            &Camera::Current,
            &FogSettings::Current,
            &ScreenTint::Draw,
            &FogSettings::Apply,
            &DecalList::Initialize,
            &DecalList::TextureName,
            &DecalList::Atlas,
            &DecalList::Begin,
            &DecalList::World,
            &DecalList::Props,
            &DecalList::Parts,
            &ShadowList::Draw,
            &ShadowList::Visit,
            &ShadowList::Query,
            &ShadowList::TextureName,
            &Sky::Initialize,
            &Sky::Prepare,
            &Sky::Draw,
            &Sky::Gradient,
            &Sky::Clouds,
            &Sky::Overcast,
            &Sky::Planar,
            &ParticleQueues::Draw,
            &ParticleQueues::Time,
            &ParticleQueues::Current,
            &SparkSystem::Draw,
            &Display::BeginFrame,
            &Display::SelectCamera,
            &Display::LightingGain,
            &Display::Current,
            &Display::ActiveGammaRamp,
            &Display::ActiveViewport,
            &Display::StageInset,
            &PictureSetup::Brightness,
            &Language::Current,
            &Language::SpeechSuffixes,
            &Mission::Levels,
            &Mission::StartNew,
            &Mission::Restart,
            &Input::Map,
            &PadSampler::Current,
            &FrontEnd::Current,
            &FrontEnd::Films,
            &FrontEnd::PALFilms,
            &FrontEnd::FilmLanguages,
            &SoundSystem::Current,
            &FrontEnd::EmptyMovie,
            &RenderWareState::Current,
            &RenderWareState::Parameters,
            &Draw2D::State,
            &Draw2D::Material,
            &Draw2D::AppliedTextures,
            &Draw2D::AppliedMaterial,
            &Draw2D::Clipping,
            &Draw2D::StageStates,
            &Draw2D::StageStateChanged,
            &Draw2D::StageStateChanges,
            &Draw2D::StageStateChangeCount,
            &Draw2D::RenderStates,
            &Draw2D::RenderStateChanged,
            &Draw2D::RenderStateChanges,
            &Draw2D::RenderStateChangeCount,
            &Draw2D::TextFont,
            &Batch2D::VertexCount,
            &Batch2D::Vertices,
            &Batch2D::Depth,
            &Batch2D::Primitive,
            &PlayerHUD::Anchors,
            &PlayerHUD::MiddleHeight,
            &Reticle::Table,
            &Pickups::Positions,
            &Pickups::Coordinates,
            &Pickups::Prompts,
            &SoundStreams::Closed,
            &SoundStreams::ReadFinished,
            &StringTable::Current,
            &StringTable::HashTable,
            &ConfirmWarning::Title,
            &ConfirmWarning::Body,
            &ConfirmWarning::SetText,
            &foundry::apt::EAString::s_EmptyInternalData,
            &gpPool,
            &gAptActionInterpreter,
            &aptReady,
            &aptTick,
            &gAptFuncs,
            &installAptFuncs,
        });
        return Symbols;
    }

    bool Input::AssignPlayer() noexcept
    {
        auto* const game = Game::Current ? Game::Get() : nullptr;
        auto* const frontEnd = FrontEnd::Current ? FrontEnd::Get() : nullptr;
        auto* const pads = PadSampler::Current ? PadSampler::Current->Get() : nullptr;
        if (!game || !frontEnd || !pads || !Map)
        {
            return false;
        }
        auto& port = pads->Ports.front();
        game->Pad = GPointer<PadDevice>::Of(&port);
        port.Assigned = 1;
        frontEnd->WaitingForStart = 0;
        *Map = bjit::guest::ToAddress(game->ButtonMap.data());
        return true;
    }
}
