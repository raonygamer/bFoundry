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
#include <type_traits>

#include <black/Symbols.hpp>

namespace
{
    /// @tparam T Typed binding owned by the running engine.
    /// @param symbol Release-independent description from the standalone catalogue.
    /// @param convention Calling convention of a non-variadic title function.
    /// @return Unresolved function or data binding.
    template <class T>
    constexpr T BindSymbol(const black::symbols::Symbol& symbol, auto... convention)
    {
        const foundry::game::CodeSite site = { { symbol.Address }, symbol.Code };
        if constexpr (std::is_constructible_v<T, std::string_view, foundry::game::CodeSite, foundry::SymbolKind>)
            return { symbol.Name, site, symbol.Function ? foundry::SymbolKind::Function : foundry::SymbolKind::Data };
        else
            return { symbol.Name, convention..., site };
    }
}

namespace foundry::apt
{
    using black::Cdecl;
    using black::Stdcall;

    constinit GPointer<StringData>::Resolved EAString::s_EmptyInternalData = BindSymbol<decltype(EAString::s_EmptyInternalData)>(black::symbols::EAString::EmptyInternalData);
    constinit GFunction<bool(InRegister<bjit::guest::Register::EAX, GPointer<Value>>, InRegister<bjit::guest::Register::EDX, GPointer<const EAString>>, GPointer<ActionInterpreter>, GPointer<Value>, std::int32_t, std::int32_t, std::int32_t)>::Resolved ActionInterpreter::SetVariable = BindSymbol<decltype(ActionInterpreter::SetVariable)>(black::symbols::ActionInterpreter::SetVariable, Stdcall);
    constinit GFunction<GPointer<Value>(InRegister<bjit::guest::Register::ECX, GPointer<ActionInterpreter>>, GPointer<Value>, GPointer<Value>, GPointer<const EAString>, std::int32_t, std::int32_t, std::int32_t)>::Resolved ActionInterpreter::GetVariable = BindSymbol<decltype(ActionInterpreter::GetVariable)>(black::symbols::ActionInterpreter::GetVariable, Stdcall);
    constinit GFunction<GPointer<String>(GPointer<const char>)>::Resolved String::Create = BindSymbol<decltype(String::Create)>(black::symbols::String::Create, Cdecl);
    constinit GFunction<void(GPointer<AnimationPool>)>::Resolved AnimationPool::RunActions = BindSymbol<decltype(AnimationPool::RunActions)>(black::symbols::AnimationPool::RunActions, Stdcall);
    constinit GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<Bounds>>, InRegister<bjit::guest::Register::ECX, GPointer<CIH>>)>::Resolved CIH::MeasureBounds = BindSymbol<decltype(CIH::MeasureBounds)>(black::symbols::CIH::MeasureBounds, Cdecl);
}

namespace black
{
    namespace apt = foundry::apt;

    constinit decltype(PadSampler::Current) PadSampler::Current = BindSymbol<decltype(PadSampler::Current)>(black::symbols::PadSampler::Current);
    constinit decltype(Game::Current) Game::Current = BindSymbol<decltype(Game::Current)>(black::symbols::Game::Current);
    constinit GFunction<GPointer<Font>(GPointer<Game>, GPointer<const char>)>::Resolved Game::FontNamed = BindSymbol<decltype(Game::FontNamed)>(black::symbols::Game::FontNamed, Stdcall);
    constinit decltype(MissionEnding::Update) MissionEnding::Update = BindSymbol<decltype(MissionEnding::Update)>(black::symbols::MissionEnding::Update, Cdecl);
    constinit decltype(World::ActivateNext) World::ActivateNext = BindSymbol<decltype(World::ActivateNext)>(black::symbols::World::ActivateNext, Cdecl);
    constinit decltype(World::Advance) World::Advance = BindSymbol<decltype(World::Advance)>(black::symbols::World::Advance, Stdcall);
    constinit decltype(LevelMemory::Instance) LevelMemory::Instance = BindSymbol<decltype(LevelMemory::Instance)>(black::symbols::LevelMemory::Instance);
    constinit decltype(LevelMemory::Reset) LevelMemory::Reset = BindSymbol<decltype(LevelMemory::Reset)>(black::symbols::LevelMemory::Reset, Stdcall);
    constinit decltype(Resources::ForgetArena) Resources::ForgetArena = BindSymbol<decltype(Resources::ForgetArena)>(black::symbols::Resources::ForgetArena, Stdcall);
    constinit decltype(PhysicsGroup::Construct) PhysicsGroup::Construct = BindSymbol<decltype(PhysicsGroup::Construct)>(black::symbols::PhysicsGroup::Construct, Stdcall);
    constinit decltype(World::Unlink) World::Unlink = BindSymbol<decltype(World::Unlink)>(black::symbols::World::Unlink, Cdecl);
    constinit decltype(World::Unload) World::Unload = BindSymbol<decltype(World::Unload)>(black::symbols::World::Unload, Stdcall);
    constinit decltype(UnitGrass::Draw) UnitGrass::Draw = BindSymbol<decltype(UnitGrass::Draw)>(black::symbols::UnitGrass::Draw, Cdecl);
    constinit decltype(UnitGrass::Collect) UnitGrass::Collect = BindSymbol<decltype(UnitGrass::Collect)>(black::symbols::UnitGrass::Collect, Cdecl);
    constinit decltype(GrassField::Submit) GrassField::Submit = BindSymbol<decltype(GrassField::Submit)>(black::symbols::GrassField::Submit, Cdecl);
    constinit decltype(GrassField::Brightness) GrassField::Brightness = BindSymbol<decltype(GrassField::Brightness)>(black::symbols::GrassField::Brightness);

    constinit decltype(UnitSlot::ConstructProps) UnitSlot::ConstructProps = BindSymbol<decltype(UnitSlot::ConstructProps)>(black::symbols::UnitSlot::ConstructProps, Stdcall);
    constinit decltype(UnitSlot::Release) UnitSlot::Release = BindSymbol<decltype(UnitSlot::Release)>(black::symbols::UnitSlot::Release, Stdcall);
    constinit decltype(UnitSlot::Activate) UnitSlot::Activate = BindSymbol<decltype(UnitSlot::Activate)>(black::symbols::UnitSlot::Activate, Stdcall);
    constinit decltype(UnitSlot::Deactivate) UnitSlot::Deactivate = BindSymbol<decltype(UnitSlot::Deactivate)>(black::symbols::UnitSlot::Deactivate, Stdcall);
    constinit decltype(UnitSlot::ResetScript) UnitSlot::ResetScript = BindSymbol<decltype(UnitSlot::ResetScript)>(black::symbols::UnitSlot::ResetScript, Cdecl);
    constinit decltype(UnitProp::RegisterPhysics) UnitProp::RegisterPhysics = BindSymbol<decltype(UnitProp::RegisterPhysics)>(black::symbols::UnitProp::RegisterPhysics, Stdcall);
    constinit decltype(UnitProp::Attach) UnitProp::Attach = BindSymbol<decltype(UnitProp::Attach)>(black::symbols::UnitProp::Attach, Stdcall);
    constinit decltype(UnitProp::Detach) UnitProp::Detach = BindSymbol<decltype(UnitProp::Detach)>(black::symbols::UnitProp::Detach, Stdcall);
    constinit decltype(CompactProp::Construct) CompactProp::Construct = BindSymbol<decltype(CompactProp::Construct)>(black::symbols::CompactProp::Construct, Cdecl);
    constinit decltype(CompactProp::Methods) CompactProp::Methods = BindSymbol<decltype(CompactProp::Methods)>(black::symbols::CompactProp::Methods);
    constinit decltype(CompoundProp::Construct) CompoundProp::Construct = BindSymbol<decltype(CompoundProp::Construct)>(black::symbols::CompoundProp::Construct, Stdcall);
    constinit decltype(CompoundProp::Methods) CompoundProp::Methods = BindSymbol<decltype(CompoundProp::Methods)>(black::symbols::CompoundProp::Methods);
    constinit decltype(Resources::FindTexture) Resources::FindTexture = BindSymbol<decltype(Resources::FindTexture)>(black::symbols::Resources::FindTexture, Stdcall);
    constinit decltype(ModelDictionary::RelocateModels) ModelDictionary::RelocateModels = BindSymbol<decltype(ModelDictionary::RelocateModels)>(black::symbols::ModelDictionary::RelocateModels, Cdecl);
    constinit decltype(Resources::FindModel) Resources::FindModel = BindSymbol<decltype(Resources::FindModel)>(black::symbols::Resources::FindModel, Stdcall);
    constinit decltype(WorldHit::Trace) WorldHit::Trace = BindSymbol<decltype(WorldHit::Trace)>(black::symbols::WorldHit::Trace, Stdcall);
    constinit decltype(ModelBundle::Relocate) ModelBundle::Relocate = BindSymbol<decltype(ModelBundle::Relocate)>(black::symbols::ModelBundle::Relocate, Cdecl);
    constinit decltype(LookController::Message) LookController::Message = BindSymbol<decltype(LookController::Message)>(black::symbols::LookController::Message, Stdcall);

    constinit decltype(LookController::ReadInput) LookController::ReadInput = BindSymbol<decltype(LookController::ReadInput)>(black::symbols::LookController::ReadInput, Cdecl);
    constinit decltype(LookController::Enter) LookController::Enter = BindSymbol<decltype(LookController::Enter)>(black::symbols::LookController::Enter, Cdecl);

    constinit decltype(DeathController::Update) DeathController::Update = BindSymbol<decltype(DeathController::Update)>(black::symbols::DeathController::Update, Cdecl);

    constinit decltype(GameState::Fail) GameState::Fail = BindSymbol<decltype(GameState::Fail)>(black::symbols::GameState::Fail, Stdcall);

    constinit decltype(GameState::Complete) GameState::Complete = BindSymbol<decltype(GameState::Complete)>(black::symbols::GameState::Complete, Stdcall);

    constinit decltype(Mission::Continue) Mission::Continue = BindSymbol<decltype(Mission::Continue)>(black::symbols::Mission::Continue, Cdecl);

    constinit decltype(CasingList::Draw) CasingList::Draw = BindSymbol<decltype(CasingList::Draw)>(black::symbols::CasingList::Draw, Stdcall);
    constinit decltype(SceneEffects::Draw) SceneEffects::Draw = BindSymbol<decltype(SceneEffects::Draw)>(black::symbols::SceneEffects::Draw, Stdcall);
    constinit decltype(CameraBlur::Update) CameraBlur::Update = BindSymbol<decltype(CameraBlur::Update)>(black::symbols::CameraBlur::Update, Cdecl);
    constinit decltype(CameraBlur::Draw) CameraBlur::Draw = BindSymbol<decltype(CameraBlur::Draw)>(black::symbols::CameraBlur::Draw, Cdecl);
    constinit decltype(EffectQuad::Initialize) EffectQuad::Initialize = BindSymbol<decltype(EffectQuad::Initialize)>(black::symbols::EffectQuad::Initialize, Cdecl);
    constinit decltype(EffectQuad::ReflectionName) EffectQuad::ReflectionName = BindSymbol<decltype(EffectQuad::ReflectionName)>(black::symbols::EffectQuad::ReflectionName);
    constinit decltype(EffectQuad::Illuminated) EffectQuad::Illuminated = BindSymbol<decltype(EffectQuad::Illuminated)>(black::symbols::EffectQuad::Illuminated);
    constinit decltype(EffectQuad::Draw) EffectQuad::Draw = BindSymbol<decltype(EffectQuad::Draw)>(black::symbols::EffectQuad::Draw, Cdecl);
    constinit decltype(SceneEffects::Current) SceneEffects::Current = BindSymbol<decltype(SceneEffects::Current)>(black::symbols::SceneEffects::Current);

    constinit decltype(SceneEffects::Neutral) SceneEffects::Neutral = BindSymbol<decltype(SceneEffects::Neutral)>(black::symbols::SceneEffects::Neutral);

    constinit decltype(UnitEffects::Detach) UnitEffects::Detach = BindSymbol<decltype(UnitEffects::Detach)>(black::symbols::UnitEffects::Detach, Cdecl);

    constinit decltype(MissionScore::RecordKill) MissionScore::RecordKill = BindSymbol<decltype(MissionScore::RecordKill)>(black::symbols::MissionScore::RecordKill, Cdecl);

    constinit decltype(WeaponDatabase::NoiseWeapons) WeaponDatabase::NoiseWeapons = BindSymbol<decltype(WeaponDatabase::NoiseWeapons)>(black::symbols::WeaponDatabase::NoiseWeapons);

    constinit decltype(WeaponDatabase::NoiseClasses) WeaponDatabase::NoiseClasses = BindSymbol<decltype(WeaponDatabase::NoiseClasses)>(black::symbols::WeaponDatabase::NoiseClasses);

    constinit decltype(Character::Submit) Character::Submit = BindSymbol<decltype(Character::Submit)>(black::symbols::Character::Submit, Stdcall);

    constinit decltype(ProjectilePool::Current) ProjectilePool::Current = BindSymbol<decltype(ProjectilePool::Current)>(black::symbols::ProjectilePool::Current);

    constinit decltype(ProjectilePool::FireGrenade) ProjectilePool::FireGrenade = BindSymbol<decltype(ProjectilePool::FireGrenade)>(black::symbols::ProjectilePool::FireGrenade, Stdcall);

    constinit decltype(ProjectilePool::ThrowGrenade) ProjectilePool::ThrowGrenade = BindSymbol<decltype(ProjectilePool::ThrowGrenade)>(black::symbols::ProjectilePool::ThrowGrenade, Stdcall);

    constinit decltype(ProjectilePool::FireRocket) ProjectilePool::FireRocket = BindSymbol<decltype(ProjectilePool::FireRocket)>(black::symbols::ProjectilePool::FireRocket, Stdcall);

    constinit decltype(ProjectilePool::DetonateGrenade) ProjectilePool::DetonateGrenade = BindSymbol<decltype(ProjectilePool::DetonateGrenade)>(black::symbols::ProjectilePool::DetonateGrenade, Stdcall);

    constinit decltype(ProjectilePool::RemoveRocket) ProjectilePool::RemoveRocket = BindSymbol<decltype(ProjectilePool::RemoveRocket)>(black::symbols::ProjectilePool::RemoveRocket, Stdcall);

    constinit decltype(Projectile::UpdateGrenade) Projectile::UpdateGrenade = BindSymbol<decltype(Projectile::UpdateGrenade)>(black::symbols::Projectile::UpdateGrenade, Stdcall);
    constinit decltype(Projectile::UpdateRocket) Projectile::UpdateRocket = BindSymbol<decltype(Projectile::UpdateRocket)>(black::symbols::Projectile::UpdateRocket, Stdcall);
    constinit decltype(Projectile::LaunchRocket) Projectile::LaunchRocket = BindSymbol<decltype(Projectile::LaunchRocket)>(black::symbols::Projectile::LaunchRocket, Cdecl);

    constinit decltype(Character::Strike) Character::Strike = BindSymbol<decltype(Character::Strike)>(black::symbols::Character::Strike, Stdcall);

    constinit decltype(Character::QueueBlast) Character::QueueBlast = BindSymbol<decltype(Character::QueueBlast)>(black::symbols::Character::QueueBlast, Stdcall);

    constinit decltype(Character::Blast) Character::Blast = BindSymbol<decltype(Character::Blast)>(black::symbols::Character::Blast, Stdcall);

    constinit decltype(Character::Impact) Character::Impact = BindSymbol<decltype(Character::Impact)>(black::symbols::Character::Impact, Stdcall);

    constinit decltype(Character::PlayerImpact) Character::PlayerImpact = BindSymbol<decltype(Character::PlayerImpact)>(black::symbols::Character::PlayerImpact, Stdcall);

    constinit decltype(Character::Crush) Character::Crush = BindSymbol<decltype(Character::Crush)>(black::symbols::Character::Crush, Stdcall);

    constinit decltype(CompactProp::Damage) CompactProp::Damage = BindSymbol<decltype(CompactProp::Damage)>(black::symbols::CompactProp::Damage, Stdcall);

    constinit decltype(CompoundProp::Damage) CompoundProp::Damage = BindSymbol<decltype(CompoundProp::Damage)>(black::symbols::CompoundProp::Damage, Stdcall);

    constinit decltype(PropAction::Methods) PropAction::Methods = BindSymbol<decltype(PropAction::Methods)>(black::symbols::PropAction::Methods);

    constinit decltype(PropAction::Trigger) PropAction::Trigger = BindSymbol<decltype(PropAction::Trigger)>(black::symbols::PropAction::Trigger, Stdcall);

    constinit decltype(AreaTrigger::Methods) AreaTrigger::Methods = BindSymbol<decltype(AreaTrigger::Methods)>(black::symbols::AreaTrigger::Methods);

    constinit decltype(SceneAction::Type31) SceneAction::Type31 = BindSymbol<decltype(SceneAction::Type31)>(black::symbols::SceneAction::Type31);

    constinit decltype(SceneAction::Type32) SceneAction::Type32 = BindSymbol<decltype(SceneAction::Type32)>(black::symbols::SceneAction::Type32);

    constinit decltype(AreaTrigger::Unit) AreaTrigger::Unit = BindSymbol<decltype(AreaTrigger::Unit)>(black::symbols::AreaTrigger::Unit, Stdcall);

    constinit decltype(AreaTrigger::Crosses) AreaTrigger::Crosses = BindSymbol<decltype(AreaTrigger::Crosses)>(black::symbols::AreaTrigger::Crosses, Stdcall);

    constinit decltype(AreaTrigger::Test) AreaTrigger::Test = BindSymbol<decltype(AreaTrigger::Test)>(black::symbols::AreaTrigger::Test, Stdcall);

    constinit decltype(Game::ResumeStreaming) Game::ResumeStreaming = BindSymbol<decltype(Game::ResumeStreaming)>(black::symbols::Game::ResumeStreaming, Stdcall);

    constinit decltype(WeaponRig::SelectDetail) WeaponRig::SelectDetail = BindSymbol<decltype(WeaponRig::SelectDetail)>(black::symbols::WeaponRig::SelectDetail, Cdecl);
    constinit decltype(WeaponRig::UpdateAttachments) WeaponRig::UpdateAttachments = BindSymbol<decltype(WeaponRig::UpdateAttachments)>(black::symbols::WeaponRig::UpdateAttachments, Stdcall);
    constinit decltype(WeaponRig::Request) WeaponRig::Request = BindSymbol<decltype(WeaponRig::Request)>(black::symbols::WeaponRig::Request, Cdecl);

    constinit decltype(AIManager::ReportShot) AIManager::ReportShot = BindSymbol<decltype(AIManager::ReportShot)>(black::symbols::AIManager::ReportShot, Stdcall);

    constinit decltype(Glass::Draw) Glass::Draw = BindSymbol<decltype(Glass::Draw)>(black::symbols::Glass::Draw, Cdecl);
    constinit decltype(LightVolume::Draw) LightVolume::Draw = BindSymbol<decltype(LightVolume::Draw)>(black::symbols::LightVolume::Draw, Cdecl);
    constinit decltype(Tracers::Initialize) Tracers::Initialize = BindSymbol<decltype(Tracers::Initialize)>(black::symbols::Tracers::Initialize, Cdecl);
    constinit decltype(Tracers::Primary) Tracers::Primary = BindSymbol<decltype(Tracers::Primary)>(black::symbols::Tracers::Primary);
    constinit decltype(Tracers::Secondary) Tracers::Secondary = BindSymbol<decltype(Tracers::Secondary)>(black::symbols::Tracers::Secondary);
    constinit decltype(Tracers::Laser) Tracers::Laser = BindSymbol<decltype(Tracers::Laser)>(black::symbols::Tracers::Laser);
    constinit decltype(Tracers::Build) Tracers::Build = BindSymbol<decltype(Tracers::Build)>(black::symbols::Tracers::Build, Stdcall);
    constinit decltype(Tracers::Advance) Tracers::Advance = BindSymbol<decltype(Tracers::Advance)>(black::symbols::Tracers::Advance, Cdecl);
    constinit decltype(Tracers::Draw) Tracers::Draw = BindSymbol<decltype(Tracers::Draw)>(black::symbols::Tracers::Draw, Cdecl);
    constinit decltype(Tracers::Add) Tracers::Add = BindSymbol<decltype(Tracers::Add)>(black::symbols::Tracers::Add, Stdcall);

    constinit decltype(FireEffects::Emit) FireEffects::Emit = BindSymbol<decltype(FireEffects::Emit)>(black::symbols::FireEffects::Emit, Stdcall);

    constinit decltype(WeaponSound::Bind) WeaponSound::Bind = BindSymbol<decltype(WeaponSound::Bind)>(black::symbols::WeaponSound::Bind, Stdcall);

    constinit decltype(Mission::Quit) Mission::Quit = BindSymbol<decltype(Mission::Quit)>(black::symbols::Mission::Quit, Cdecl);

    constinit decltype(Mission::QuitFailed) Mission::QuitFailed = BindSymbol<decltype(Mission::QuitFailed)>(black::symbols::Mission::QuitFailed, Cdecl);

    constinit decltype(AIBrain::Construct) AIBrain::Construct = BindSymbol<decltype(AIBrain::Construct)>(black::symbols::AIBrain::Construct, Cdecl);

    constinit decltype(AIBrain::Initialize) AIBrain::Initialize = BindSymbol<decltype(AIBrain::Initialize)>(black::symbols::AIBrain::Initialize, Stdcall);

    constinit decltype(Objective::Advance) Objective::Advance = BindSymbol<decltype(Objective::Advance)>(black::symbols::Objective::Advance, Cdecl);

    constinit decltype(ObjectiveAction::Trigger) ObjectiveAction::Trigger = BindSymbol<decltype(ObjectiveAction::Trigger)>(black::symbols::ObjectiveAction::Trigger, Stdcall);

    constinit decltype(MissionScore::Current) MissionScore::Current = BindSymbol<decltype(MissionScore::Current)>(black::symbols::MissionScore::Current);

    constinit decltype(Inventory::Limits) Inventory::Limits = BindSymbol<decltype(Inventory::Limits)>(black::symbols::Inventory::Limits);
    constinit decltype(Inventory::AddAmmo) Inventory::AddAmmo = BindSymbol<decltype(Inventory::AddAmmo)>(black::symbols::Inventory::AddAmmo, Stdcall);
    constinit decltype(Inventory::TakeAmmo) Inventory::TakeAmmo = BindSymbol<decltype(Inventory::TakeAmmo)>(black::symbols::Inventory::TakeAmmo, Cdecl);
    constinit decltype(Inventory::ResetAmmo) Inventory::ResetAmmo = BindSymbol<decltype(Inventory::ResetAmmo)>(black::symbols::Inventory::ResetAmmo, Cdecl);
    constinit decltype(Inventory::BeginTake) Inventory::BeginTake = BindSymbol<decltype(Inventory::BeginTake)>(black::symbols::Inventory::BeginTake, Stdcall);

    constinit decltype(Pickup::Update) Pickup::Update = BindSymbol<decltype(Pickup::Update)>(black::symbols::Pickup::Update, Stdcall);

    constinit decltype(PickupManager::Remove) PickupManager::Remove = BindSymbol<decltype(PickupManager::Remove)>(black::symbols::PickupManager::Remove, Stdcall);

    constinit decltype(PickupManager::DropWeapon) PickupManager::DropWeapon = BindSymbol<decltype(PickupManager::DropWeapon)>(black::symbols::PickupManager::DropWeapon, Stdcall);

    constinit decltype(Pickup::Refresh) Pickup::Refresh = BindSymbol<decltype(Pickup::Refresh)>(black::symbols::Pickup::Refresh, Stdcall);

    constinit decltype(PickupManager::Drop) PickupManager::Drop = BindSymbol<decltype(PickupManager::Drop)>(black::symbols::PickupManager::Drop, Stdcall);

    constinit decltype(PickupManager::Spawn) PickupManager::Spawn = BindSymbol<decltype(PickupManager::Spawn)>(black::symbols::PickupManager::Spawn, Stdcall);
    constinit decltype(PickupManager::Current) PickupManager::Current = BindSymbol<decltype(PickupManager::Current)>(black::symbols::PickupManager::Current);
    constinit decltype(PickupManager::Reset) PickupManager::Reset = BindSymbol<decltype(PickupManager::Reset)>(black::symbols::PickupManager::Reset, Cdecl);
    constinit decltype(PickupManager::Clear) PickupManager::Clear = BindSymbol<decltype(PickupManager::Clear)>(black::symbols::PickupManager::Clear, Cdecl);
    constinit decltype(PickupManager::Initialize) PickupManager::Initialize = BindSymbol<decltype(PickupManager::Initialize)>(black::symbols::PickupManager::Initialize, Cdecl);
    constinit decltype(ProfileManager::Current) ProfileManager::Current = BindSymbol<decltype(ProfileManager::Current)>(black::symbols::ProfileManager::Current);
    constinit decltype(ProfileManager::Sign) ProfileManager::Sign = BindSymbol<decltype(ProfileManager::Sign)>(black::symbols::ProfileManager::Sign, Cdecl);
    constinit decltype(ProfileManager::Verify) ProfileManager::Verify = BindSymbol<decltype(ProfileManager::Verify)>(black::symbols::ProfileManager::Verify, Cdecl);
    constinit decltype(World::Current) World::Current = BindSymbol<decltype(World::Current)>(black::symbols::World::Current);
    constinit decltype(ProcessHeap::Current) ProcessHeap::Current = BindSymbol<decltype(ProcessHeap::Current)>(black::symbols::ProcessHeap::Current);
    constinit GPointer<std::uint32_t>::Resolved GameTimer::Frame = BindSymbol<decltype(GameTimer::Frame)>(black::symbols::GameTimer::Frame);
    constinit GPointer<float>::Resolved GameTimer::RetailStep = BindSymbol<decltype(GameTimer::RetailStep)>(black::symbols::GameTimer::RetailStep);
    constinit GPointer<Random>::Resolved Random::Particles = BindSymbol<decltype(Random::Particles)>(black::symbols::Random::Particles);
    constinit GPointer<Random>::Resolved Random::Weapons = BindSymbol<decltype(Random::Weapons)>(black::symbols::Random::Weapons);
    constinit decltype(PhysicsAssembly::Construct) PhysicsAssembly::Construct = BindSymbol<decltype(PhysicsAssembly::Construct)>(black::symbols::PhysicsAssembly::Construct, Cdecl);
    constinit decltype(PhysicsAssembly::Wake) PhysicsAssembly::Wake = BindSymbol<decltype(PhysicsAssembly::Wake)>(black::symbols::PhysicsAssembly::Wake, Cdecl);
    constinit decltype(PhysicsWorld::PrepareJoints) PhysicsWorld::PrepareJoints = BindSymbol<decltype(PhysicsWorld::PrepareJoints)>(black::symbols::PhysicsWorld::PrepareJoints, Cdecl);
    constinit decltype(PhysicsWorld::PrepareContacts) PhysicsWorld::PrepareContacts = BindSymbol<decltype(PhysicsWorld::PrepareContacts)>(black::symbols::PhysicsWorld::PrepareContacts, Cdecl);
    constinit decltype(PhysicsWorld::Integrate) PhysicsWorld::Integrate = BindSymbol<decltype(PhysicsWorld::Integrate)>(black::symbols::PhysicsWorld::Integrate, Cdecl);
    constinit decltype(PhysicsWorld::SolveContacts) PhysicsWorld::SolveContacts = BindSymbol<decltype(PhysicsWorld::SolveContacts)>(black::symbols::PhysicsWorld::SolveContacts, Cdecl);
    constinit decltype(PhysicsWorld::SolveJoints) PhysicsWorld::SolveJoints = BindSymbol<decltype(PhysicsWorld::SolveJoints)>(black::symbols::PhysicsWorld::SolveJoints, Cdecl);
    constinit decltype(PhysicsWorld::SolveCombined) PhysicsWorld::SolveCombined = BindSymbol<decltype(PhysicsWorld::SolveCombined)>(black::symbols::PhysicsWorld::SolveCombined, Cdecl);
    constinit decltype(PhysicsLimits::Defaults) PhysicsLimits::Defaults = BindSymbol<decltype(PhysicsLimits::Defaults)>(black::symbols::PhysicsLimits::Defaults);
    constinit decltype(PhysicsSolver::MeasureSolver) PhysicsSolver::MeasureSolver = BindSymbol<decltype(PhysicsSolver::MeasureSolver)>(black::symbols::PhysicsSolver::MeasureSolver, Cdecl);
    constinit decltype(PhysicsSolver::MeasurePairs) PhysicsSolver::MeasurePairs = BindSymbol<decltype(PhysicsSolver::MeasurePairs)>(black::symbols::PhysicsSolver::MeasurePairs, Cdecl);
    constinit decltype(PhysicsSolver::Construct) PhysicsSolver::Construct = BindSymbol<decltype(PhysicsSolver::Construct)>(black::symbols::PhysicsSolver::Construct, Cdecl);
    constinit decltype(PhysicsSolver::ConstructPairs) PhysicsSolver::ConstructPairs = BindSymbol<decltype(PhysicsSolver::ConstructPairs)>(black::symbols::PhysicsSolver::ConstructPairs, Cdecl);
    constinit decltype(PhysicsSolver::BindPairs) PhysicsSolver::BindPairs = BindSymbol<decltype(PhysicsSolver::BindPairs)>(black::symbols::PhysicsSolver::BindPairs, Stdcall);
    constinit decltype(PhysicsSolver::Attach) PhysicsSolver::Attach = BindSymbol<decltype(PhysicsSolver::Attach)>(black::symbols::PhysicsSolver::Attach, Stdcall);
    constinit decltype(PhysicsSolver::Detach) PhysicsSolver::Detach = BindSymbol<decltype(PhysicsSolver::Detach)>(black::symbols::PhysicsSolver::Detach, Stdcall);
    constinit decltype(ShapeMethods::Box) ShapeMethods::Box = BindSymbol<decltype(ShapeMethods::Box)>(black::symbols::ShapeMethods::Box);
    constinit decltype(PhysicsSystem::BodyOwners) PhysicsSystem::BodyOwners = BindSymbol<decltype(PhysicsSystem::BodyOwners)>(black::symbols::PhysicsSystem::BodyOwners);
    constinit decltype(PhysicsSystem::BeginMission) PhysicsSystem::BeginMission = BindSymbol<decltype(PhysicsSystem::BeginMission)>(black::symbols::PhysicsSystem::BeginMission, Cdecl);
    constinit decltype(PhysicsSystem::RegisterCharacter) PhysicsSystem::RegisterCharacter = BindSymbol<decltype(PhysicsSystem::RegisterCharacter)>(black::symbols::PhysicsSystem::RegisterCharacter, Stdcall);
    constinit decltype(PhysicsSystem::FindCollider) PhysicsSystem::FindCollider = BindSymbol<decltype(PhysicsSystem::FindCollider)>(black::symbols::PhysicsSystem::FindCollider, Cdecl);
    constinit decltype(PhysicsSystem::RemoveProp) PhysicsSystem::RemoveProp = BindSymbol<decltype(PhysicsSystem::RemoveProp)>(black::symbols::PhysicsSystem::RemoveProp, Stdcall);
    constinit decltype(PhysicsSystem::RemoveCharacter) PhysicsSystem::RemoveCharacter = BindSymbol<decltype(PhysicsSystem::RemoveCharacter)>(black::symbols::PhysicsSystem::RemoveCharacter, Stdcall);
    constinit decltype(PhysicsSystem::Current) PhysicsSystem::Current = BindSymbol<decltype(PhysicsSystem::Current)>(black::symbols::PhysicsSystem::Current);

    constinit decltype(DecalList::Initialize) DecalList::Initialize = BindSymbol<decltype(DecalList::Initialize)>(black::symbols::DecalList::Initialize, Cdecl);
    constinit decltype(DecalList::TextureName) DecalList::TextureName = BindSymbol<decltype(DecalList::TextureName)>(black::symbols::DecalList::TextureName);
    constinit decltype(DecalList::Atlas) DecalList::Atlas = BindSymbol<decltype(DecalList::Atlas)>(black::symbols::DecalList::Atlas);
    constinit decltype(DecalList::Begin) DecalList::Begin = BindSymbol<decltype(DecalList::Begin)>(black::symbols::DecalList::Begin, Cdecl);
    constinit decltype(DecalList::World) DecalList::World = BindSymbol<decltype(DecalList::World)>(black::symbols::DecalList::World, Cdecl);
    constinit decltype(DecalList::Props) DecalList::Props = BindSymbol<decltype(DecalList::Props)>(black::symbols::DecalList::Props, Cdecl);
    constinit decltype(DecalList::Parts) DecalList::Parts = BindSymbol<decltype(DecalList::Parts)>(black::symbols::DecalList::Parts, Cdecl);
    constinit decltype(ShadowList::Draw) ShadowList::Draw = BindSymbol<decltype(ShadowList::Draw)>(black::symbols::ShadowList::Draw, Stdcall);
    constinit decltype(ShadowList::Visit) ShadowList::Visit = BindSymbol<decltype(ShadowList::Visit)>(black::symbols::ShadowList::Visit, Cdecl);
    constinit decltype(ShadowList::Query) ShadowList::Query = BindSymbol<decltype(ShadowList::Query)>(black::symbols::ShadowList::Query, Stdcall);
    constinit decltype(ShadowList::TextureName) ShadowList::TextureName = BindSymbol<decltype(ShadowList::TextureName)>(black::symbols::ShadowList::TextureName);
    constinit decltype(Sky::Initialize) Sky::Initialize = BindSymbol<decltype(Sky::Initialize)>(black::symbols::Sky::Initialize, Cdecl);
    constinit decltype(Sky::Prepare) Sky::Prepare = BindSymbol<decltype(Sky::Prepare)>(black::symbols::Sky::Prepare, Cdecl);
    constinit decltype(Sky::Draw) Sky::Draw = BindSymbol<decltype(Sky::Draw)>(black::symbols::Sky::Draw, Cdecl);
    constinit decltype(Sky::Gradient) Sky::Gradient = BindSymbol<decltype(Sky::Gradient)>(black::symbols::Sky::Gradient);
    constinit decltype(Sky::Clouds) Sky::Clouds = BindSymbol<decltype(Sky::Clouds)>(black::symbols::Sky::Clouds);
    constinit decltype(Sky::Overcast) Sky::Overcast = BindSymbol<decltype(Sky::Overcast)>(black::symbols::Sky::Overcast);
    constinit decltype(Sky::Planar) Sky::Planar = BindSymbol<decltype(Sky::Planar)>(black::symbols::Sky::Planar);
    constinit decltype(ParticleQueues::Draw) ParticleQueues::Draw = BindSymbol<decltype(ParticleQueues::Draw)>(black::symbols::ParticleQueues::Draw, Cdecl);
    constinit decltype(ParticleQueues::Time) ParticleQueues::Time = BindSymbol<decltype(ParticleQueues::Time)>(black::symbols::ParticleQueues::Time);
    constinit decltype(ParticleQueues::Current) ParticleQueues::Current = BindSymbol<decltype(ParticleQueues::Current)>(black::symbols::ParticleQueues::Current);
    constinit decltype(SparkSystem::Draw) SparkSystem::Draw = BindSymbol<decltype(SparkSystem::Draw)>(black::symbols::SparkSystem::Draw, Cdecl);
    constinit decltype(FogSettings::Current) FogSettings::Current = BindSymbol<decltype(FogSettings::Current)>(black::symbols::FogSettings::Current);
    constinit decltype(ScreenTint::Draw) ScreenTint::Draw = BindSymbol<decltype(ScreenTint::Draw)>(black::symbols::ScreenTint::Draw, Stdcall);
    constinit decltype(FogSettings::Apply) FogSettings::Apply = BindSymbol<decltype(FogSettings::Apply)>(black::symbols::FogSettings::Apply, Stdcall);
    constinit decltype(Display::BeginFrame) Display::BeginFrame = BindSymbol<decltype(Display::BeginFrame)>(black::symbols::Display::BeginFrame, Cdecl);
    constinit decltype(Display::SelectCamera) Display::SelectCamera = BindSymbol<decltype(Display::SelectCamera)>(black::symbols::Display::SelectCamera, Cdecl);
    constinit decltype(Display::LightingGain) Display::LightingGain = BindSymbol<decltype(Display::LightingGain)>(black::symbols::Display::LightingGain);
    constinit decltype(Display::Current) Display::Current = BindSymbol<decltype(Display::Current)>(black::symbols::Display::Current);
    constinit GPointer<const GammaRamp>::Resolved Display::ActiveGammaRamp = BindSymbol<decltype(Display::ActiveGammaRamp)>(black::symbols::Display::ActiveGammaRamp);
    constinit GPointer<Viewport>::Resolved Display::ActiveViewport = BindSymbol<decltype(Display::ActiveViewport)>(black::symbols::Display::ActiveViewport);
    constinit GPointer<float>::Resolved Display::StageInset = BindSymbol<decltype(Display::StageInset)>(black::symbols::Display::StageInset);
    constinit GPointer<std::int32_t>::Resolved PictureSetup::Brightness = BindSymbol<decltype(PictureSetup::Brightness)>(black::symbols::PictureSetup::Brightness);
    constinit GPointer<std::uint32_t>::Resolved Language::Current = BindSymbol<decltype(Language::Current)>(black::symbols::Language::Current);
    constinit GPointer<const std::uint8_t>::Resolved Mission::Levels = BindSymbol<decltype(Mission::Levels)>(black::symbols::Mission::Levels);
    constinit GFunction<void(GPointer<const char>)>::Resolved Mission::StartNew = BindSymbol<decltype(Mission::StartNew)>(black::symbols::Mission::StartNew, Cdecl);
    constinit GFunction<void(GPointer<const char>)>::Resolved Mission::Restart = BindSymbol<decltype(Mission::Restart)>(black::symbols::Mission::Restart, Cdecl);
    constinit GPointer<std::uint32_t>::Resolved Input::Map = BindSymbol<decltype(Input::Map)>(black::symbols::Input::Map);
    constinit GPointer<std::uint32_t>::Resolved Language::SpeechSuffixes = BindSymbol<decltype(Language::SpeechSuffixes)>(black::symbols::Language::SpeechSuffixes);

    constinit decltype(FrontEnd::Current) FrontEnd::Current = BindSymbol<decltype(FrontEnd::Current)>(black::symbols::FrontEnd::Current);
    constinit decltype(FrontEnd::PALFilms) FrontEnd::PALFilms = BindSymbol<decltype(FrontEnd::PALFilms)>(black::symbols::FrontEnd::PALFilms);
    constinit decltype(FrontEnd::FilmLanguages) FrontEnd::FilmLanguages = BindSymbol<decltype(FrontEnd::FilmLanguages)>(black::symbols::FrontEnd::FilmLanguages);
    constinit GPointer<FilmEntry>::Resolved FrontEnd::Films = BindSymbol<decltype(FrontEnd::Films)>(black::symbols::FrontEnd::Films);
    constinit GPointer<const char>::Resolved FrontEnd::EmptyMovie = BindSymbol<decltype(FrontEnd::EmptyMovie)>(black::symbols::FrontEnd::EmptyMovie);

    constinit decltype(DrawPalette::Select) DrawPalette::Select = BindSymbol<decltype(DrawPalette::Select)>(black::symbols::DrawPalette::Select, Stdcall);
    constinit decltype(RenderWareState::SetVertexProgram) RenderWareState::SetVertexProgram = BindSymbol<decltype(RenderWareState::SetVertexProgram)>(black::symbols::RenderWareState::SetVertexProgram, Cdecl);
    constinit decltype(RenderWareState::SetPixelProgram) RenderWareState::SetPixelProgram = BindSymbol<decltype(RenderWareState::SetPixelProgram)>(black::symbols::RenderWareState::SetPixelProgram, Cdecl);
    constinit decltype(RenderWareState::Open) RenderWareState::Open = BindSymbol<decltype(RenderWareState::Open)>(black::symbols::RenderWareState::Open, Cdecl);
    constinit decltype(RenderWareState::Current) RenderWareState::Current = BindSymbol<decltype(RenderWareState::Current)>(black::symbols::RenderWareState::Current);
    constinit decltype(RenderWareState::Parameters) RenderWareState::Parameters = BindSymbol<decltype(RenderWareState::Parameters)>(black::symbols::RenderWareState::Parameters);
    constinit decltype(Draw2D::State) Draw2D::State = BindSymbol<decltype(Draw2D::State)>(black::symbols::Draw2D::State);
    constinit GPointer<bjit::guest::Address>::Resolved Draw2D::Material = BindSymbol<decltype(Draw2D::Material)>(black::symbols::Draw2D::Material);
    constinit GPointer<bjit::guest::Address>::Resolved Draw2D::AppliedTextures = BindSymbol<decltype(Draw2D::AppliedTextures)>(black::symbols::Draw2D::AppliedTextures);
    constinit GPointer<bjit::guest::Address>::Resolved Draw2D::AppliedMaterial = BindSymbol<decltype(Draw2D::AppliedMaterial)>(black::symbols::Draw2D::AppliedMaterial);
    constinit GPointer<std::uint32_t>::Resolved Draw2D::Clipping = BindSymbol<decltype(Draw2D::Clipping)>(black::symbols::Draw2D::Clipping);
    constinit GPointer<std::uint32_t>::Resolved Draw2D::StageStates = BindSymbol<decltype(Draw2D::StageStates)>(black::symbols::Draw2D::StageStates);
    constinit GPointer<std::uint32_t>::Resolved Draw2D::StageStateChanged = BindSymbol<decltype(Draw2D::StageStateChanged)>(black::symbols::Draw2D::StageStateChanged);
    constinit GPointer<std::uint32_t>::Resolved Draw2D::StageStateChanges = BindSymbol<decltype(Draw2D::StageStateChanges)>(black::symbols::Draw2D::StageStateChanges);
    constinit GPointer<std::uint32_t>::Resolved Draw2D::StageStateChangeCount = BindSymbol<decltype(Draw2D::StageStateChangeCount)>(black::symbols::Draw2D::StageStateChangeCount);
    constinit GPointer<std::uint32_t>::Resolved Draw2D::RenderStates = BindSymbol<decltype(Draw2D::RenderStates)>(black::symbols::Draw2D::RenderStates);
    constinit GPointer<std::uint32_t>::Resolved Draw2D::RenderStateChanged = BindSymbol<decltype(Draw2D::RenderStateChanged)>(black::symbols::Draw2D::RenderStateChanged);
    constinit GPointer<std::uint32_t>::Resolved Draw2D::RenderStateChanges = BindSymbol<decltype(Draw2D::RenderStateChanges)>(black::symbols::Draw2D::RenderStateChanges);
    constinit GPointer<std::uint32_t>::Resolved Draw2D::RenderStateChangeCount = BindSymbol<decltype(Draw2D::RenderStateChangeCount)>(black::symbols::Draw2D::RenderStateChangeCount);
    constinit decltype(Draw2D::TextFont) Draw2D::TextFont = BindSymbol<decltype(Draw2D::TextFont)>(black::symbols::Draw2D::TextFont);
    constinit GPointer<std::uint32_t>::Resolved Batch2D::VertexCount = BindSymbol<decltype(Batch2D::VertexCount)>(black::symbols::Batch2D::VertexCount);
    constinit GPointer<Batch2D::Vertex>::Resolved Batch2D::Vertices = BindSymbol<decltype(Batch2D::Vertices)>(black::symbols::Batch2D::Vertices);
    constinit GPointer<float>::Resolved Batch2D::Depth = BindSymbol<decltype(Batch2D::Depth)>(black::symbols::Batch2D::Depth);
    constinit GPointer<std::uint32_t>::Resolved Batch2D::Primitive = BindSymbol<decltype(Batch2D::Primitive)>(black::symbols::Batch2D::Primitive);

    constinit GPointer<HUDAnchor>::Resolved PlayerHUD::Anchors = BindSymbol<decltype(PlayerHUD::Anchors)>(black::symbols::PlayerHUD::Anchors);
    constinit GPointer<float>::Resolved PlayerHUD::MiddleHeight = BindSymbol<decltype(PlayerHUD::MiddleHeight)>(black::symbols::PlayerHUD::MiddleHeight);
    constinit decltype(Reticle::Table) Reticle::Table = BindSymbol<decltype(Reticle::Table)>(black::symbols::Reticle::Table);
    constinit decltype(Pickups::Positions) Pickups::Positions = BindSymbol<decltype(Pickups::Positions)>(black::symbols::Pickups::Positions);
    constinit GPointer<float>::Resolved Pickups::Coordinates = BindSymbol<decltype(Pickups::Coordinates)>(black::symbols::Pickups::Coordinates);
    constinit decltype(Pickups::Prompts) Pickups::Prompts = BindSymbol<decltype(Pickups::Prompts)>(black::symbols::Pickups::Prompts);

    constinit GPointer<void>::Resolved SoundStreams::Closed = BindSymbol<decltype(SoundStreams::Closed)>(black::symbols::SoundStreams::Closed);
    constinit GPointer<void>::Resolved SoundStreams::ReadFinished = BindSymbol<decltype(SoundStreams::ReadFinished)>(black::symbols::SoundStreams::ReadFinished);

    constinit GFunction<GPointer<std::uint8_t>(std::uint32_t)>::Resolved Kernel::MmAllocateContiguousMemory = BindSymbol<decltype(Kernel::MmAllocateContiguousMemory)>(black::symbols::Kernel::MmAllocateContiguousMemory, Stdcall);

    constinit GPointer<bjit::guest::Address>::Resolved StringTable::Current = BindSymbol<decltype(StringTable::Current)>(black::symbols::StringTable::Current);
    constinit GPointer<std::uint32_t>::Resolved StringTable::HashTable = BindSymbol<decltype(StringTable::HashTable)>(black::symbols::StringTable::HashTable);

    constinit GPointer<void>::Resolved ConfirmWarning::Title = BindSymbol<decltype(ConfirmWarning::Title)>(black::symbols::ConfirmWarning::Title);
    constinit GPointer<void>::Resolved ConfirmWarning::Body = BindSymbol<decltype(ConfirmWarning::Body)>(black::symbols::ConfirmWarning::Body);
    constinit GFunction<void()>::Resolved ConfirmWarning::SetText = BindSymbol<decltype(ConfirmWarning::SetText)>(black::symbols::ConfirmWarning::SetText, Cdecl);

    constinit decltype(gpPool) gpPool = BindSymbol<decltype(gpPool)>(black::symbols::GpPool);
    constinit GPointer<apt::ActionInterpreter>::Resolved gAptActionInterpreter = BindSymbol<decltype(gAptActionInterpreter)>(black::symbols::GAptActionInterpreter);
    constinit GPointer<std::uint32_t>::Resolved aptReady = BindSymbol<decltype(aptReady)>(black::symbols::AptReady);
    constinit GPointer<std::uint32_t>::Resolved aptTick = BindSymbol<decltype(aptTick)>(black::symbols::AptTick);
    constinit GPointer<apt::UserFunctions>::Resolved gAptFuncs = BindSymbol<decltype(gAptFuncs)>(black::symbols::GAptFuncs);
    constinit GFunction<void()>::Resolved installAptFuncs = BindSymbol<decltype(installAptFuncs)>(black::symbols::InstallAptFuncs, Cdecl);
    constinit GFunction<GPointer<void>(std::uint32_t)>::Resolved Allocator::Malloc = BindSymbol<decltype(Allocator::Malloc)>(black::symbols::Allocator::Malloc, Cdecl);
    constinit GFunction<GPointer<void>(GPointer<void>, std::uint32_t)>::Resolved Allocator::Realloc = BindSymbol<decltype(Allocator::Realloc)>(black::symbols::Allocator::Realloc, Cdecl);
    constinit GFunction<void(GPointer<void>)>::Resolved Allocator::Free = BindSymbol<decltype(Allocator::Free)>(black::symbols::Allocator::Free, Cdecl);
    constinit decltype(Allocator::Reserve) Allocator::Reserve = BindSymbol<decltype(Allocator::Reserve)>(black::symbols::Allocator::Reserve, Cdecl);

    constinit GFunction<void()>::Resolved FrontEnd::Draw = BindSymbol<decltype(FrontEnd::Draw)>(black::symbols::FrontEnd::Draw, Cdecl);
    constinit GFunction<void()>::Resolved FrontEnd::RebuildText = BindSymbol<decltype(FrontEnd::RebuildText)>(black::symbols::FrontEnd::RebuildText, Cdecl);
    constinit decltype(SoundSystem::Current) SoundSystem::Current = BindSymbol<decltype(SoundSystem::Current)>(black::symbols::SoundSystem::Current);
    constinit GFunction<void(std::uint32_t)>::Resolved FrontEnd::PlaySound = BindSymbol<decltype(FrontEnd::PlaySound)>(black::symbols::FrontEnd::PlaySound, Cdecl);
    constinit decltype(FrontEnd::SoundNames) FrontEnd::SoundNames = BindSymbol<decltype(FrontEnd::SoundNames)>(black::symbols::FrontEnd::SoundNames);
    constinit GFunction<std::uint32_t(std::uint32_t, std::uint32_t, GPointer<const char>)>::Resolved FrontEnd::LoadSound = BindSymbol<decltype(FrontEnd::LoadSound)>(black::symbols::FrontEnd::LoadSound, Cdecl);
    constinit GPointer<void>::Resolved FrontEnd::StartApt = BindSymbol<decltype(FrontEnd::StartApt)>(black::symbols::FrontEnd::StartApt);
    constinit GPointer<void>::Resolved FrontEnd::StopApt = BindSymbol<decltype(FrontEnd::StopApt)>(black::symbols::FrontEnd::StopApt);
    constinit GPointer<void>::Resolved FrontEnd::RegisterNative = BindSymbol<decltype(FrontEnd::RegisterNative)>(black::symbols::FrontEnd::RegisterNative);
    constinit GFunction<void(GPointer<const char>)>::Resolved FrontEnd::StartBootCheckProfile = BindSymbol<decltype(FrontEnd::StartBootCheckProfile)>(black::symbols::FrontEnd::StartBootCheckProfile, Cdecl);
    constinit GFunction<void(GPointer<const char>)>::Resolved FrontEnd::StartAutosaveSettings = BindSymbol<decltype(FrontEnd::StartAutosaveSettings)>(black::symbols::FrontEnd::StartAutosaveSettings, Cdecl);
    constinit GFunction<void(GPointer<const char>)>::Resolved FrontEnd::ListenForPlayer = BindSymbol<decltype(FrontEnd::ListenForPlayer)>(black::symbols::FrontEnd::ListenForPlayer, Cdecl);
    constinit GPointer<void>::Resolved FrontEnd::BindVariable = BindSymbol<decltype(FrontEnd::BindVariable)>(black::symbols::FrontEnd::BindVariable);
    constinit GFunction<GPointer<const ContainerEntry>(InRegister<bjit::guest::Register::EAX, GPointer<const char>>, GPointer<FrontEnd>)>::Resolved FrontEnd::FindMovie = BindSymbol<decltype(FrontEnd::FindMovie)>(black::symbols::FrontEnd::FindMovie, Stdcall);
    constinit GPointer<void>::Resolved FrontEnd::RememberPage = BindSymbol<decltype(FrontEnd::RememberPage)>(black::symbols::FrontEnd::RememberPage);
    constinit GPointer<void>::Resolved FrontEndState::Enter = BindSymbol<decltype(FrontEndState::Enter)>(black::symbols::FrontEndState::Enter);
    constinit GPointer<void>::Resolved FrontEndState::Update = BindSymbol<decltype(FrontEndState::Update)>(black::symbols::FrontEndState::Update);
    constinit GPointer<void>::Resolved FrontEndState::Leave = BindSymbol<decltype(FrontEndState::Leave)>(black::symbols::FrontEndState::Leave);

    constinit decltype(Draw2D::Restore) Draw2D::Restore = BindSymbol<decltype(Draw2D::Restore)>(black::symbols::Draw2D::Restore, Cdecl);
    constinit decltype(Draw2D::SetAddressing) Draw2D::SetAddressing = BindSymbol<decltype(Draw2D::SetAddressing)>(black::symbols::Draw2D::SetAddressing, Cdecl);
    constinit decltype(Draw2D::SetFiltering) Draw2D::SetFiltering = BindSymbol<decltype(Draw2D::SetFiltering)>(black::symbols::Draw2D::SetFiltering, Cdecl);
    constinit decltype(Draw2D::SetBlend) Draw2D::SetBlend = BindSymbol<decltype(Draw2D::SetBlend)>(black::symbols::Draw2D::SetBlend, Cdecl);
    constinit decltype(Draw2D::SetPrimitive) Draw2D::SetPrimitive = BindSymbol<decltype(Draw2D::SetPrimitive)>(black::symbols::Draw2D::SetPrimitive, Cdecl);
    constinit GFunction<void()>::Resolved Draw2D::Begin = BindSymbol<decltype(Draw2D::Begin)>(black::symbols::Draw2D::Begin, Cdecl);
    constinit GFunction<void(GPointer<const Font>, GPointer<const char16_t>, float, float, float, GPointer<const std::array<float, 4>>)>::Resolved Draw2D::Text = BindSymbol<decltype(Draw2D::Text)>(black::symbols::Draw2D::Text, Stdcall);
    constinit GFunction<void()>::Resolved Draw2D::End = BindSymbol<decltype(Draw2D::End)>(black::symbols::Draw2D::End, Cdecl);
    constinit GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<const std::array<float, 2>>>, InRegister<bjit::guest::Register::ECX, GPointer<const std::array<float, 2>>>)>::Resolved Draw2D::Clip = BindSymbol<decltype(Draw2D::Clip)>(black::symbols::Draw2D::Clip, Cdecl);
    constinit GFunction<void()>::Resolved Draw2D::ApplyMaterial = BindSymbol<decltype(Draw2D::ApplyMaterial)>(black::symbols::Draw2D::ApplyMaterial, Cdecl);
    constinit GFunction<void(GPointer<const float>)>::Resolved Draw2D::SolidRectangle = BindSymbol<decltype(Draw2D::SolidRectangle)>(black::symbols::Draw2D::SolidRectangle, Cdecl);

    constinit GFunction<void()>::Resolved Batch2D::Flush = BindSymbol<decltype(Batch2D::Flush)>(black::symbols::Batch2D::Flush, Cdecl);
    constinit GFunction<void(GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)>::Resolved Batch2D::SolidRectangles = BindSymbol<decltype(Batch2D::SolidRectangles)>(black::symbols::Batch2D::SolidRectangles, Cdecl);
    constinit GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<const float>>, InRegister<bjit::guest::Register::ECX, GPointer<const float>>, GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)>::Resolved Batch2D::TexturedStrip = BindSymbol<decltype(Batch2D::TexturedStrip)>(black::symbols::Batch2D::TexturedStrip, Cdecl);
    constinit GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<const float>>, InRegister<bjit::guest::Register::ECX, GPointer<const float>>, GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)>::Resolved Batch2D::TexturedRectangles = BindSymbol<decltype(Batch2D::TexturedRectangles)>(black::symbols::Batch2D::TexturedRectangles, Cdecl);

    constinit decltype(RenderCamera::Begin) RenderCamera::Begin = BindSymbol<decltype(RenderCamera::Begin)>(black::symbols::RenderCamera::Begin, Cdecl);
    constinit decltype(CameraState::Select) CameraState::Select = BindSymbol<decltype(CameraState::Select)>(black::symbols::CameraState::Select, Cdecl);
    constinit decltype(Camera::Current) Camera::Current = BindSymbol<decltype(Camera::Current)>(black::symbols::Camera::Current);
    constinit GFunction<void(InRegister<bjit::guest::Register::EDI, GPointer<GameCamera>>)>::Resolved GameCamera::Update = BindSymbol<decltype(GameCamera::Update)>(black::symbols::GameCamera::Update, Cdecl);
    constinit GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<DrawList>>)>::Resolved DrawList::Draw = BindSymbol<decltype(DrawList::Draw)>(black::symbols::DrawList::Draw, Cdecl);

    constinit GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<Character>>, InRegister<bjit::guest::Register::EBX, GPointer<const std::array<float, 4>>>)>::Resolved Character::Place = BindSymbol<decltype(Character::Place)>(black::symbols::Character::Place, Cdecl);
    constinit GFunction<void(InRegister<bjit::guest::Register::EBX, GPointer<Character>>, std::uint64_t)>::Resolved Character::SetWeaponModel = BindSymbol<decltype(Character::SetWeaponModel)>(black::symbols::Character::SetWeaponModel, Stdcall);
    constinit GFunction<bool(InRegister<bjit::guest::Register::ECX, GPointer<Character>>)>::Resolved Character::TakeHealthPack = BindSymbol<decltype(Character::TakeHealthPack)>(black::symbols::Character::TakeHealthPack, Cdecl);
    constinit GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<Character>>, std::uint32_t)>::Resolved Character::UseHealthPack = BindSymbol<decltype(Character::UseHealthPack)>(black::symbols::Character::UseHealthPack, Stdcall);
    constinit GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<Character>>, std::uint32_t)>::Resolved Character::SetUpPlayer = BindSymbol<decltype(Character::SetUpPlayer)>(black::symbols::Character::SetUpPlayer, Stdcall);

    constinit GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<Inventory>>, InRegister<bjit::guest::Register::EAX, std::uint32_t>)>::Resolved Inventory::SetSlots = BindSymbol<decltype(Inventory::SetSlots)>(black::symbols::Inventory::SetSlots, Cdecl);
    constinit GFunction<bool(InRegister<bjit::guest::Register::EAX, GPointer<Inventory>>, std::uint32_t)>::Resolved Inventory::CanTake = BindSymbol<decltype(Inventory::CanTake)>(black::symbols::Inventory::CanTake, Stdcall);
    constinit GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<Inventory>>)>::Resolved Inventory::Take = BindSymbol<decltype(Inventory::Take)>(black::symbols::Inventory::Take, Cdecl);
    constinit GFunction<void(InRegister<bjit::guest::Register::EBX, GPointer<Loadout>>, InRegister<bjit::guest::Register::EAX, std::uint32_t>)>::Resolved Loadout::Save = BindSymbol<decltype(Loadout::Save)>(black::symbols::Loadout::Save, Cdecl);
    constinit GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<Loadout>>, GPointer<const void>)>::Resolved Loadout::SetDefault = BindSymbol<decltype(Loadout::SetDefault)>(black::symbols::Loadout::SetDefault, Stdcall);

    constinit decltype(MissionObjects::Current) MissionObjects::Current = BindSymbol<decltype(MissionObjects::Current)>(black::symbols::MissionObjects::Current);
    constinit decltype(Character::RefreshCollider) Character::RefreshCollider = BindSymbol<decltype(Character::RefreshCollider)>(black::symbols::Character::RefreshCollider, Cdecl);
    constinit decltype(Character::SetPosition) Character::SetPosition = BindSymbol<decltype(Character::SetPosition)>(black::symbols::Character::SetPosition, Cdecl);
    constinit decltype(Character::TakeDamage) Character::TakeDamage = BindSymbol<decltype(Character::TakeDamage)>(black::symbols::Character::TakeDamage, Stdcall);
    constinit decltype(Character::Die) Character::Die = BindSymbol<decltype(Character::Die)>(black::symbols::Character::Die, Stdcall);
    constinit decltype(Character::DeathManager) Character::DeathManager = BindSymbol<decltype(Character::DeathManager)>(black::symbols::Character::DeathManager);
    constinit decltype(FormationMember::Destination) FormationMember::Destination = BindSymbol<decltype(FormationMember::Destination)>(black::symbols::FormationMember::Destination, Stdcall);
    constinit decltype(AINavigation::CanStep) AINavigation::CanStep = BindSymbol<decltype(AINavigation::CanStep)>(black::symbols::AINavigation::CanStep, Cdecl);
    constinit decltype(AINavigation::Step) AINavigation::Step = BindSymbol<decltype(AINavigation::Step)>(black::symbols::AINavigation::Step, Stdcall);
    constinit decltype(AIBrain::Animate) AIBrain::Animate = BindSymbol<decltype(AIBrain::Animate)>(black::symbols::AIBrain::Animate, Cdecl);
    constinit decltype(AIBrain::Perceive) AIBrain::Perceive = BindSymbol<decltype(AIBrain::Perceive)>(black::symbols::AIBrain::Perceive, Stdcall);
    constinit decltype(ThreatList::Nearest) ThreatList::Nearest = BindSymbol<decltype(ThreatList::Nearest)>(black::symbols::ThreatList::Nearest, Cdecl);
    constinit decltype(ThreatList::Gather) ThreatList::Gather = BindSymbol<decltype(ThreatList::Gather)>(black::symbols::ThreatList::Gather, Stdcall);
    constinit decltype(CharacterList::Insert) CharacterList::Insert = BindSymbol<decltype(CharacterList::Insert)>(black::symbols::CharacterList::Insert, Cdecl);
    constinit decltype(Soldier::Initialize) Soldier::Initialize = BindSymbol<decltype(Soldier::Initialize)>(black::symbols::Soldier::Initialize, Stdcall);
    constinit decltype(SoldierRig::Initialize) SoldierRig::Initialize = BindSymbol<decltype(SoldierRig::Initialize)>(black::symbols::SoldierRig::Initialize, Stdcall);
    constinit decltype(AnimationStorage::Current) AnimationStorage::Current = BindSymbol<decltype(AnimationStorage::Current)>(black::symbols::AnimationStorage::Current);
    constinit decltype(BehaviourGroup::Construct) BehaviourGroup::Construct = BindSymbol<decltype(BehaviourGroup::Construct)>(black::symbols::BehaviourGroup::Construct, Stdcall);
    constinit decltype(BehaviourGroup::Release) BehaviourGroup::Release = BindSymbol<decltype(BehaviourGroup::Release)>(black::symbols::BehaviourGroup::Release, Stdcall);
    constinit decltype(BehaviourGroup::Initialize) BehaviourGroup::Initialize = BindSymbol<decltype(BehaviourGroup::Initialize)>(black::symbols::BehaviourGroup::Initialize, Cdecl);

    constinit decltype(CharacterPool::Create) CharacterPool::Create = BindSymbol<decltype(CharacterPool::Create)>(black::symbols::CharacterPool::Create, Stdcall);
    constinit decltype(CharacterPool::MakeRoom) CharacterPool::MakeRoom = BindSymbol<decltype(CharacterPool::MakeRoom)>(black::symbols::CharacterPool::MakeRoom, Cdecl);
    constinit decltype(CharacterPool::Release) CharacterPool::Release = BindSymbol<decltype(CharacterPool::Release)>(black::symbols::CharacterPool::Release, Stdcall);
    constinit decltype(CharacterPool::ReleaseUnit) CharacterPool::ReleaseUnit = BindSymbol<decltype(CharacterPool::ReleaseUnit)>(black::symbols::CharacterPool::ReleaseUnit, Cdecl);
    constinit decltype(CharacterSpawn::Spawn) CharacterSpawn::Spawn = BindSymbol<decltype(CharacterSpawn::Spawn)>(black::symbols::CharacterSpawn::Spawn, Cdecl);
    constinit decltype(Bullet::Step) Bullet::Step = BindSymbol<decltype(Bullet::Step)>(black::symbols::Bullet::Step, Stdcall);
    constinit decltype(BulletPool::Update) BulletPool::Update = BindSymbol<decltype(BulletPool::Update)>(black::symbols::BulletPool::Update, Stdcall);
    constinit decltype(BulletPool::Spawn) BulletPool::Spawn = BindSymbol<decltype(BulletPool::Spawn)>(black::symbols::BulletPool::Spawn, Stdcall);
    constinit decltype(CompactProp::Change) CompactProp::Change = BindSymbol<decltype(CompactProp::Change)>(black::symbols::CompactProp::Change, Stdcall);
    constinit decltype(CompoundProp::Change) CompoundProp::Change = BindSymbol<decltype(CompoundProp::Change)>(black::symbols::CompoundProp::Change, Stdcall);
    constinit decltype(CharacterPool::Current) CharacterPool::Current = BindSymbol<decltype(CharacterPool::Current)>(black::symbols::CharacterPool::Current);
    constinit decltype(CharacterSpawn::Create) CharacterSpawn::Create = BindSymbol<decltype(CharacterSpawn::Create)>(black::symbols::CharacterSpawn::Create, Stdcall);
    constinit decltype(CharacterSpawn::Enlist) CharacterSpawn::Enlist = BindSymbol<decltype(CharacterSpawn::Enlist)>(black::symbols::CharacterSpawn::Enlist, Stdcall);
    constinit decltype(CharacterSpawn::Initialize) CharacterSpawn::Initialize = BindSymbol<decltype(CharacterSpawn::Initialize)>(black::symbols::CharacterSpawn::Initialize, Stdcall);
    constinit decltype(CharacterSpawn::Update) CharacterSpawn::Update = BindSymbol<decltype(CharacterSpawn::Update)>(black::symbols::CharacterSpawn::Update, Cdecl);
    constinit decltype(CharacterSpawn::Methods) CharacterSpawn::Methods = BindSymbol<decltype(CharacterSpawn::Methods)>(black::symbols::CharacterSpawn::Methods);
    constinit decltype(HoldOrder::Methods) HoldOrder::Methods = BindSymbol<decltype(HoldOrder::Methods)>(black::symbols::HoldOrder::Methods);
    constinit decltype(UnitAction::Type27) UnitAction::Type27 = BindSymbol<decltype(UnitAction::Type27)>(black::symbols::UnitAction::Type27);
    constinit decltype(UnitAction::Type39) UnitAction::Type39 = BindSymbol<decltype(UnitAction::Type39)>(black::symbols::UnitAction::Type39);
    constinit decltype(UnitAction::Type40) UnitAction::Type40 = BindSymbol<decltype(UnitAction::Type40)>(black::symbols::UnitAction::Type40);
    constinit decltype(UnitAction::Type41) UnitAction::Type41 = BindSymbol<decltype(UnitAction::Type41)>(black::symbols::UnitAction::Type41);
    constinit decltype(UnitAction::Type42) UnitAction::Type42 = BindSymbol<decltype(UnitAction::Type42)>(black::symbols::UnitAction::Type42);
    constinit decltype(MissionObjects::UpdateContinuous) MissionObjects::UpdateContinuous = BindSymbol<decltype(MissionObjects::UpdateContinuous)>(black::symbols::MissionObjects::UpdateContinuous, Stdcall);
    constinit decltype(MissionObjects::ClearTarget) MissionObjects::ClearTarget = BindSymbol<decltype(MissionObjects::ClearTarget)>(black::symbols::MissionObjects::ClearTarget, Cdecl);
    constinit decltype(MissionObjects::FindTarget) MissionObjects::FindTarget = BindSymbol<decltype(MissionObjects::FindTarget)>(black::symbols::MissionObjects::FindTarget, Stdcall);
    constinit decltype(MissionObjects::FindArea) MissionObjects::FindArea = BindSymbol<decltype(MissionObjects::FindArea)>(black::symbols::MissionObjects::FindArea, Stdcall);
    constinit decltype(MissionObjects::Update) MissionObjects::Update = BindSymbol<decltype(MissionObjects::Update)>(black::symbols::MissionObjects::Update, Stdcall);
    constinit decltype(CharacterModels::Relocate) CharacterModels::Relocate = BindSymbol<decltype(CharacterModels::Relocate)>(black::symbols::CharacterModels::Relocate, Cdecl);
    constinit decltype(CharacterModels::TypeKeys) CharacterModels::TypeKeys = BindSymbol<decltype(CharacterModels::TypeKeys)>(black::symbols::CharacterModels::TypeKeys);
    constinit decltype(MissionObjects::FindOrder) MissionObjects::FindOrder = BindSymbol<decltype(MissionObjects::FindOrder)>(black::symbols::MissionObjects::FindOrder, Stdcall);
    constinit decltype(ScriptObject::FireLinks) ScriptObject::FireLinks = BindSymbol<decltype(ScriptObject::FireLinks)>(black::symbols::ScriptObject::FireLinks, Stdcall);
    constinit decltype(AIManager::Current) AIManager::Current = BindSymbol<decltype(AIManager::Current)>(black::symbols::AIManager::Current);
    constinit GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<AIBrain>>)>::Resolved AIBrain::Think = BindSymbol<decltype(AIBrain::Think)>(black::symbols::AIBrain::Think, Cdecl);
    constinit GFunction<std::int32_t(GPointer<std::array<TargetRecord, 3>>, std::int32_t, std::uint32_t)>::Resolved AIBrain::Remember = BindSymbol<decltype(AIBrain::Remember)>(black::symbols::AIBrain::Remember, Stdcall);
    constinit GFunction<void(InRegister<bjit::guest::Register::EDI, GPointer<TargetRecord>>, GPointer<std::array<TargetRecord, 3>>)>::Resolved TargetRecord::ScoreTargets = BindSymbol<decltype(TargetRecord::ScoreTargets)>(black::symbols::TargetRecord::ScoreTargets, Stdcall);

    constinit decltype(WeaponDatabase::Current) WeaponDatabase::Current = BindSymbol<decltype(WeaponDatabase::Current)>(black::symbols::WeaponDatabase::Current);
    constinit GFunction<std::int8_t(InRegister<bjit::guest::Register::ECX, GPointer<WeaponDatabase>>, std::uint64_t)>::Resolved WeaponDatabase::Find = BindSymbol<decltype(WeaponDatabase::Find)>(black::symbols::WeaponDatabase::Find, Stdcall);
    constinit GFunction<GPointer<WeaponInstance>(InRegister<bjit::guest::Register::EDI, GPointer<WeaponDatabase>>, GPointer<Character>, std::uint32_t, std::uint32_t)>::Resolved WeaponDatabase::Create = BindSymbol<decltype(WeaponDatabase::Create)>(black::symbols::WeaponDatabase::Create, Stdcall);
    constinit GFunction<bool(InRegister<bjit::guest::Register::EBX, GPointer<WeaponInstance>>)>::Resolved WeaponInstance::Release = BindSymbol<decltype(WeaponInstance::Release)>(black::symbols::WeaponInstance::Release, Cdecl);
    constinit GFunction<bool(InRegister<bjit::guest::Register::EAX, std::uint32_t>, InRegister<bjit::guest::Register::ECX, GPointer<Character>>, InRegister<bjit::guest::Register::EDX, GPointer<WeaponInstance>>, std::uint32_t)>::Resolved WeaponInstance::Initialize = BindSymbol<decltype(WeaponInstance::Initialize)>(black::symbols::WeaponInstance::Initialize, Stdcall);
    constinit GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<WeaponInstance>>, InRegister<bjit::guest::Register::ECX, std::uint32_t>)>::Resolved WeaponInstance::SetRounds = BindSymbol<decltype(WeaponInstance::SetRounds)>(black::symbols::WeaponInstance::SetRounds, Cdecl);

    constinit GFunction<void(std::uint32_t)>::Resolved HUDList::Draw = BindSymbol<decltype(HUDList::Draw)>(black::symbols::HUDList::Draw, Stdcall);

    constinit GFunction<std::int32_t(std::uint32_t, std::uint32_t)>::Resolved Pickups::LayOutLine = BindSymbol<decltype(Pickups::LayOutLine)>(black::symbols::Pickups::LayOutLine, Cdecl);

    constinit GFunction<void(std::uint32_t)>::Resolved SoundStreams::Service = BindSymbol<decltype(SoundStreams::Service)>(black::symbols::SoundStreams::Service, Stdcall);

    constinit GPointer<void>::Resolved Movie::Load = BindSymbol<decltype(Movie::Load)>(black::symbols::Movie::Load);
    constinit GPointer<void>::Resolved MoviePlayer::PreparePath = BindSymbol<decltype(MoviePlayer::PreparePath)>(black::symbols::MoviePlayer::PreparePath);
    constinit GPointer<void>::Resolved MovieStream::Open = BindSymbol<decltype(MovieStream::Open)>(black::symbols::MovieStream::Open);

    constinit GFunction<void(std::uint32_t, bjit::guest::Address)>::Resolved D3DDevice::SetTexture = BindSymbol<decltype(D3DDevice::SetTexture)>(black::symbols::D3DDevice::SetTexture, Stdcall);

    constinit GFunction<bool(GPointer<World>)>::Resolved World::Load = BindSymbol<decltype(World::Load)>(black::symbols::World::Load, Stdcall);
    constinit GFunction<void(std::uint32_t)>::Resolved World::WaitForLoader = BindSymbol<decltype(World::WaitForLoader)>(black::symbols::World::WaitForLoader, Stdcall);

    constinit decltype(WeaponInstance::Melee) WeaponInstance::Melee = BindSymbol<decltype(WeaponInstance::Melee)>(black::symbols::WeaponInstance::Melee, Stdcall);
    constinit GFunction<void(GPointer<WeaponInstance>, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t)>::Resolved WeaponInstance::UpdateFire = BindSymbol<decltype(WeaponInstance::UpdateFire)>(black::symbols::WeaponInstance::UpdateFire, Stdcall);
    constinit GFunction<void(GPointer<AnimationController>)>::Resolved AnimationController::Update = BindSymbol<decltype(AnimationController::Update)>(black::symbols::AnimationController::Update, Stdcall);

    constinit GFunction<GPointer<const char>(InRegister<bjit::guest::Register::ECX, bjit::guest::Address>, std::uint32_t)>::Resolved StringTable::Lookup = BindSymbol<decltype(StringTable::Lookup)>(black::symbols::StringTable::Lookup, Stdcall);

    constinit GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<const char>>, GPointer<const char>, GPointer<char>, std::int32_t, ...)>::Resolved AptCallFunction = BindSymbol<decltype(AptCallFunction)>(black::symbols::AptCallFunction);
    constinit GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<const char>>, GPointer<const char>, GPointer<char>, std::int32_t, ...)>::Resolved AptCallFunctionWithValues = BindSymbol<decltype(AptCallFunctionWithValues)>(black::symbols::AptCallFunctionWithValues);
    constinit GFunction<void(GPointer<const char>, GPointer<const char>)>::Resolved AptSetVariable = BindSymbol<decltype(AptSetVariable)>(black::symbols::AptSetVariable, Cdecl);
    constinit GFunction<GPointer<foundry::apt::CIH>(InRegister<bjit::guest::Register::EAX, std::uint32_t>)>::Resolved AptGetAnimationAtLevel = BindSymbol<decltype(AptGetAnimationAtLevel)>(black::symbols::AptGetAnimationAtLevel, Cdecl);
    constinit GFunction<void(std::uint32_t)>::Resolved AptAdvance = BindSymbol<decltype(AptAdvance)>(black::symbols::AptAdvance, Cdecl);
    constinit GFunction<void(std::uint32_t, std::uint32_t)>::Resolved AptDisplay = BindSymbol<decltype(AptDisplay)>(black::symbols::AptDisplay, Stdcall);

    constinit GFunction<GPointer<const char>()>::Resolved AptGetVersion = BindSymbol<decltype(AptGetVersion)>(black::symbols::AptGetVersion, Cdecl);
    constinit GPointer<void>::Resolved AptInitialize = BindSymbol<decltype(AptInitialize)>(black::symbols::AptInitialize);
    constinit GPointer<void>::Resolved AptShutdown = BindSymbol<decltype(AptShutdown)>(black::symbols::AptShutdown);
    constinit GPointer<void>::Resolved AptAllocatorInitialize = BindSymbol<decltype(AptAllocatorInitialize)>(black::symbols::AptAllocatorInitialize);
    constinit GPointer<void>::Resolved AptAllocatorShutdown = BindSymbol<decltype(AptAllocatorShutdown)>(black::symbols::AptAllocatorShutdown);
    constinit GPointer<void>::Resolved AptCompleteAnimationAsyncLoad = BindSymbol<decltype(AptCompleteAnimationAsyncLoad)>(black::symbols::AptCompleteAnimationAsyncLoad);
    constinit GPointer<void>::Resolved aptLoadMovie = BindSymbol<decltype(aptLoadMovie)>(black::symbols::AptLoadMovie);
    constinit GPointer<void>::Resolved aptGetVariable = BindSymbol<decltype(aptGetVariable)>(black::symbols::AptGetVariable);

    constinit decltype(CampaignProgress::Live) CampaignProgress::Live = BindSymbol<decltype(CampaignProgress::Live)>(black::symbols::CampaignProgress::Live);
    constinit decltype(Completion::Weights) Completion::Weights = BindSymbol<decltype(Completion::Weights)>(black::symbols::Completion::Weights);
    constinit decltype(Completion::RankScale) Completion::RankScale = BindSymbol<decltype(Completion::RankScale)>(black::symbols::Completion::RankScale);
    constinit decltype(WeaponSound::Fire) WeaponSound::Fire = BindSymbol<decltype(WeaponSound::Fire)>(black::symbols::WeaponSound::Fire, Stdcall);
    constinit decltype(WeaponSound::Update) WeaponSound::Update = BindSymbol<decltype(WeaponSound::Update)>(black::symbols::WeaponSound::Update, Stdcall);
    constinit decltype(ImpactSound::Queue) ImpactSound::Queue = BindSymbol<decltype(ImpactSound::Queue)>(black::symbols::ImpactSound::Queue, Stdcall);
    constinit decltype(ImpactSound::Resolve) ImpactSound::Resolve = BindSymbol<decltype(ImpactSound::Resolve)>(black::symbols::ImpactSound::Resolve, Stdcall);
    constinit decltype(ImpactSound::Play) ImpactSound::Play = BindSymbol<decltype(ImpactSound::Play)>(black::symbols::ImpactSound::Play, Stdcall);
    constinit decltype(ExplosionSound::Announce) ExplosionSound::Announce = BindSymbol<decltype(ExplosionSound::Announce)>(black::symbols::ExplosionSound::Announce, Stdcall);
    constinit decltype(ExplosionSound::Request) ExplosionSound::Request = BindSymbol<decltype(ExplosionSound::Request)>(black::symbols::ExplosionSound::Request, Stdcall);
    constinit decltype(ExplosionSound::Start) ExplosionSound::Start = BindSymbol<decltype(ExplosionSound::Start)>(black::symbols::ExplosionSound::Start, Stdcall);
    constinit decltype(ExplosionSound::Schedule) ExplosionSound::Schedule = BindSymbol<decltype(ExplosionSound::Schedule)>(black::symbols::ExplosionSound::Schedule, Stdcall);
    constinit decltype(ExplosionSound::Bass) ExplosionSound::Bass = BindSymbol<decltype(ExplosionSound::Bass)>(black::symbols::ExplosionSound::Bass, Stdcall);
    constinit decltype(Hearing::Register) Hearing::Register = BindSymbol<decltype(Hearing::Register)>(black::symbols::Hearing::Register, Stdcall);
    constinit decltype(FireMode::Fire) FireMode::Fire = BindSymbol<decltype(FireMode::Fire)>(black::symbols::FireMode::Fire, Stdcall);
    constinit decltype(AmbientPlayer::Register) AmbientPlayer::Register = BindSymbol<decltype(AmbientPlayer::Register)>(black::symbols::AmbientPlayer::Register, Stdcall);
    constinit decltype(AmbientPlayer::Reset) AmbientPlayer::Reset = BindSymbol<decltype(AmbientPlayer::Reset)>(black::symbols::AmbientPlayer::Reset, Stdcall);
    constinit decltype(PassBySound::BulletBy) PassBySound::BulletBy = BindSymbol<decltype(PassBySound::BulletBy)>(black::symbols::PassBySound::BulletBy, Stdcall);
    constinit decltype(PassBySound::FrontGain) PassBySound::FrontGain = BindSymbol<decltype(PassBySound::FrontGain)>(black::symbols::PassBySound::FrontGain);
    constinit decltype(PassBySound::LFEGain) PassBySound::LFEGain = BindSymbol<decltype(PassBySound::LFEGain)>(black::symbols::PassBySound::LFEGain);
    constinit decltype(PassBySound::SurroundGain) PassBySound::SurroundGain = BindSymbol<decltype(PassBySound::SurroundGain)>(black::symbols::PassBySound::SurroundGain);
    constinit decltype(PassBySound::OverridePan) PassBySound::OverridePan = BindSymbol<decltype(PassBySound::OverridePan)>(black::symbols::PassBySound::OverridePan);
    constinit decltype(SoundChannelPool::Acquire) SoundChannelPool::Acquire = BindSymbol<decltype(SoundChannelPool::Acquire)>(black::symbols::SoundChannelPool::Acquire, Cdecl);
    constinit decltype(SoundChannelPool::Update) SoundChannelPool::Update = BindSymbol<decltype(SoundChannelPool::Update)>(black::symbols::SoundChannelPool::Update, Stdcall);
    constinit decltype(PlayRequest::Defaults) PlayRequest::Defaults = BindSymbol<decltype(PlayRequest::Defaults)>(black::symbols::PlayRequest::Defaults);
    constinit decltype(SoundChannel::Play) SoundChannel::Play = BindSymbol<decltype(SoundChannel::Play)>(black::symbols::SoundChannel::Play, Stdcall);
    constinit decltype(SoundChannel::SetSpeakerGains) SoundChannel::SetSpeakerGains = BindSymbol<decltype(SoundChannel::SetSpeakerGains)>(black::symbols::SoundChannel::SetSpeakerGains, Stdcall);
    constinit decltype(SoundSample::Table) SoundSample::Table = BindSymbol<decltype(SoundSample::Table)>(black::symbols::SoundSample::Table);
    constinit decltype(SoundDictionary::Search) SoundDictionary::Search = BindSymbol<decltype(SoundDictionary::Search)>(black::symbols::SoundDictionary::Search, Stdcall);
    constinit decltype(GunSoundTable::Find) GunSoundTable::Find = BindSymbol<decltype(GunSoundTable::Find)>(black::symbols::GunSoundTable::Find, Stdcall);
    constinit decltype(WaveFormat::PCM) WaveFormat::PCM = BindSymbol<decltype(WaveFormat::PCM)>(black::symbols::WaveFormat::PCM);
    constinit decltype(WaveFormat::ADPCM) WaveFormat::ADPCM = BindSymbol<decltype(WaveFormat::ADPCM)>(black::symbols::WaveFormat::ADPCM);
    constinit decltype(SoundQueue::Submit) SoundQueue::Submit = BindSymbol<decltype(SoundQueue::Submit)>(black::symbols::SoundQueue::Submit, Stdcall);
    constinit decltype(Wave::Create) Wave::Create = BindSymbol<decltype(Wave::Create)>(black::symbols::Wave::Create, Cdecl);
    constinit decltype(Wave::Destroy) Wave::Destroy = BindSymbol<decltype(Wave::Destroy)>(black::symbols::Wave::Destroy, Cdecl);
    constinit decltype(WavePlacement::Preset) WavePlacement::Preset = BindSymbol<decltype(WavePlacement::Preset)>(black::symbols::WavePlacement::Preset);
    constinit decltype(WavePlacement::Location) WavePlacement::Location = BindSymbol<decltype(WavePlacement::Location)>(black::symbols::WavePlacement::Location);
    constinit decltype(WavePlacement::Size) WavePlacement::Size = BindSymbol<decltype(WavePlacement::Size)>(black::symbols::WavePlacement::Size);
    constinit decltype(SoundArena::Allocate) SoundArena::Allocate = BindSymbol<decltype(SoundArena::Allocate)>(black::symbols::SoundArena::Allocate, Cdecl);
    constinit decltype(SoundOutput::Configure) SoundOutput::Configure = BindSymbol<decltype(SoundOutput::Configure)>(black::symbols::SoundOutput::Configure, Stdcall);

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
