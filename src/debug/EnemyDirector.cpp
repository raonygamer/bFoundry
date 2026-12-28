#include <foundry/debug/EnemyDirector.hpp>

#include <foundry/black/AI.hpp>
#include <foundry/black/Character.hpp>
#include <foundry/black/CharacterModels.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/black/MissionObjects.hpp>
#include <foundry/black/Sound.hpp>
#include <foundry/black/Weapon.hpp>
#include <foundry/debug/CharacterPlacement.hpp>
#include <foundry/debug/FreeCamera.hpp>
#include <foundry/debug/MissionTools.hpp>
#include <foundry/debug/PlayerDirector.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Logger.hpp>
#include <foundry/Runtime.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace foundry::debug
{
    namespace
    {
        /// Above any score the game gives, the points its scripts mark included.
        constexpr float ForcedScore = 1e7f;
        /// The score the game gives no target at all.
        constexpr float IgnoredScore = -1000.f;
        /// What the game gives a new character.
        constexpr float FullHealth = 100.f;
        constexpr float BringDistance = 6.f; ///< Horizontal placement distance in metres in front of the camera.
        constexpr float VisitDistance = 4.f; ///< Separation in metres when moving the player to another character.
        constexpr float CarryDistance = 5.f; ///< Distance in metres along the camera's forward axis.
        /// From a character's feet to the middle of its body, which the camera holds a carried one by.
        constexpr float CarryHeight = 0.9f;

        /// Names in character type order starting at AIBrain::FirstSquad.
        constexpr std::array<std::string_view, 3> Squad = { "Matt", "Tom", "Cae" };
        /// Role labels in character type order starting at AIBrain::FirstEnemy.
        constexpr std::array<std::string_view, 7> Enemies = { "Regular", "Soldier", "Shock", "Large", "Shield", "Commando", "Elite" };

        /// Resolves a stand-alone enemy point without taking ownership of a script link.
        ///
        /// @param source Index into this mission's spawn table.
        /// @return A borrowed spawn point, or null on a missing record, squad or linked encounter.
        const black::CharacterSpawn* FindSpawn(std::uint32_t source) noexcept
        {
            if (!PlayerDirector::GetPlayer() || !black::CharacterSpawn::Create || !black::Character::Place)
            {
                return nullptr;
            }
            const black::MissionObjects* const objects = black::MissionObjects::Get();
            if (!objects || !objects->Spawns || source >= objects->SpawnCount)
            {
                return nullptr;
            }
            const black::CharacterSpawn* const point = objects->Spawns[source].Get();
            if (!point || point->Object.Links || !point->Data || !point->Definition || !point->Definition->Profile)
            {
                return nullptr;
            }
            const std::uint32_t kind = point->Definition->Kind;
            return kind >= black::CharacterDefinition::FirstEnemy && kind <= black::CharacterDefinition::LastEnemy ? point : nullptr;
        }

        /// Tests the coordinates before calling guest code with them.
        ///
        /// @param feet World coordinates.
        /// @param heading Yaw in radians.
        /// @return True when all four components are finite.
        bool ValidPose(const std::array<float, 3>& feet, float heading) noexcept
        {
            return std::isfinite(heading) && std::ranges::all_of(feet, [](float value)
            {
                return std::isfinite(value);
            });
        }

        /// Selects the corresponding freeze flag.
        ///
        /// @param index Valid brain index.
        /// @return Single-bit mask.
        std::uint32_t Bit(std::uint32_t index) noexcept
        {
            return 1u << index;
        }

        /// Finds the brain that owns a scored target array.
        ///
        /// @param targets Address of the game's three records passed to scoring.
        /// @return Borrowed brain or null if the manager or array is absent.
        black::AIBrain* Owner(const std::array<black::TargetRecord, 3>* targets) noexcept
        {
            black::AIManager* const manager = black::AIManager::Current ? black::AIManager::Get() : nullptr;
            if (!manager)
            {
                return nullptr;
            }
            const auto found = std::ranges::find_if(manager->Brains, [targets](const black::AIBrain& brain)
            {
                return &brain.Targets == targets;
            });
            return found != manager->Brains.end() ? &*found : nullptr;
        }
    }

    EnemyDirector::EnemyDirector(CharacterPlacement& placer, FreeCamera& freeCamera) noexcept :
        placement(placer),
        camera(freeCamera)
    {
        for (std::atomic<std::int32_t>& id : forcedID)
        {
            id.store(NoTarget, std::memory_order_relaxed);
        }
        forced.fill(NoTarget);
    }

    bool EnemyDirector::Install(HookGroup& hooks)
    {
        if (!black::AIManager::Current || !black::AIBrain::Think || !black::TargetRecord::ScoreTargets)
        {
            Logger::Warn("debug: AI commands disabled: brains not found");
            return false;
        }
        hooks.HookFunction(black::AIBrain::Think, [this](auto& original, GPointer<black::AIBrain> found)
        {
            black::AIBrain& brain = *found;
            const bool brainFrozen = freezeAll.load(std::memory_order_relaxed) || (brain.Index < BrainCount && (frozen.load(std::memory_order_relaxed) & Bit(brain.Index)) != 0);
            // A character dying or leaving still needs its brain.
            if (!brainFrozen || brain.Remove != 0 || !brain.Body || brain.Body->LifeState != black::Character::Alive)
            {
                original(found);
                return;
            }
            // Think normally replaces last frame's movement and weapon requests.
            brain.ClearActions();
        });
        if (black::CharacterSpawn::Create)
        {
            hooks.HookFunction(black::CharacterSpawn::Create, [this](auto& original, GPointer<void> links, std::uint32_t linkCount, std::uint32_t group, std::uint32_t tag, GPointer<std::uint32_t> context, GPointer<black::CharacterDefinition> definition, GPointer<void> data, std::uint32_t orderLow, std::uint32_t orderHigh) -> GPointer<black::Character>
            {
                if (AreSpawnsBlocked() && !summoning.load(std::memory_order_relaxed) && definition->Kind >= black::CharacterDefinition::FirstEnemy)
                {
                    return {};
                }
                return original(links, linkCount, group, tag, context, definition, data, orderLow, orderHigh);
            });
        }
        hooks.HookFunction(black::TargetRecord::ScoreTargets, [this](auto& original, GPointer<black::TargetRecord> record, GPointer<std::array<black::TargetRecord, 3>> targets)
        {
            original(record, targets);
            const black::AIBrain* const brain = Owner(targets.Get());
            if (!brain || record->ID < 0 || brain->Index >= BrainCount)
            {
                return;
            }
            if (record->ID == forcedID[brain->Index].load(std::memory_order_relaxed))
            {
                record->Score += ForcedScore;
                return;
            }
            const black::Character* const player = ignorePlayer.load(std::memory_order_relaxed) ? PlayerDirector::GetPlayer() : nullptr;
            if (player && record->ID == player->TargetID)
            {
                record->Score = IgnoredScore;
            }
        });
        return true;
    }

    bool EnemyDirector::HasBody(const black::UnitSlot& slot, std::uint32_t type)
    {
        const black::World* const world = black::World::Current ? black::World::Get() : nullptr;
        if (!world || !world->GunSounds || slot.State != black::UnitSlot::Ready || !slot.Stage)
        {
            return false;
        }
        const GPointer<black::CharacterModels> shared = world->GunSounds->Characters;
        const GPointer<black::CharacterModels> own = slot.Stage->Models;
        return (shared && shared->Has(type)) || (own && own->Has(type));
    }

    black::AIBrain* EnemyDirector::Brain(std::uint32_t index) noexcept
    {
        black::AIManager* const manager = black::AIManager::Current && PlayerDirector::GetPlayer() ? black::AIManager::Get() : nullptr;
        if (!manager || index >= BrainCount)
        {
            return nullptr;
        }
        black::AIBrain& found = manager->Brains[index];
        return found.IsRunning() ? &found : nullptr;
    }

    const black::AIBrain* EnemyDirector::TargetBrain(std::uint32_t index) noexcept
    {
        if (index < BrainCount)
        {
            return Brain(index);
        }
        const auto* pool = black::CharacterPool::Get();
        if (pool && index < pool->Capacity && PlayerDirector::GetPlayer())
        {
            for (auto actor : pool->Active())
            {
                if (actor && actor->Brain && actor->Brain->Index == index && actor->Brain->IsRunning() && !actor->Brain->Remove)
                {
                    return actor->Brain.Get();
                }
            }
        }
        return nullptr;
    }

    std::string_view EnemyDirector::CharacterName(std::uint32_t type) noexcept
    {
        if (type >= black::AIBrain::FirstSquad && type < black::AIBrain::FirstSquad + Squad.size())
        {
            return Squad[type - black::AIBrain::FirstSquad];
        }
        if (type >= black::AIBrain::FirstEnemy && type < black::AIBrain::FirstEnemy + Enemies.size())
        {
            return Enemies[type - black::AIBrain::FirstEnemy];
        }
        return "Character";
    }

    std::string_view EnemyDirector::Firing(const black::AIBrain& brain) noexcept
    {
        const black::FiringBehaviour* const behaviour = brain.Behaviour.Get();
        if (!behaviour)
        {
            return "holding fire";
        }
        if (behaviour == &brain.Bursts)
        {
            return "bursts";
        }
        if (behaviour == &brain.SingleShots)
        {
            return "single shots";
        }
        if (behaviour == &brain.Rocket)
        {
            return "rocket";
        }
        if (behaviour == &brain.Sniping.Common)
        {
            return "sniping";
        }
        return "sweeping";
    }

    std::int32_t EnemyDirector::Target(const black::AIBrain& brain) noexcept
    {
        if (brain.Selected < 0 || static_cast<std::size_t>(brain.Selected) >= brain.Targets.size())
        {
            return NoTarget;
        }
        const std::int32_t id = brain.Targets[static_cast<std::size_t>(brain.Selected)].ID;
        if (const black::Character* const player = PlayerDirector::GetPlayer(); player && id == player->TargetID)
        {
            return PlayerTarget;
        }
        const auto* pool = black::CharacterPool::Get();
        if (pool && id >= 0)
        {
            for (auto actor : pool->Active())
            {
                if (actor && actor->TargetID == id && actor->Brain && actor->Brain->IsRunning() && !actor->Brain->Remove && actor->Brain->Index < pool->Capacity)
                {
                    return static_cast<std::int32_t>(actor->Brain->Index);
                }
            }
        }
        return PointTarget;
    }

    void EnemyDirector::Forget(std::uint32_t index) noexcept
    {
        frozen.fetch_and(~Bit(index), std::memory_order_relaxed);
        forcedID[index].store(NoTarget, std::memory_order_relaxed);
        forced[index] = NoTarget;
        if (carried == index)
        {
            carried.reset();
        }
    }

    void EnemyDirector::ClearOverrides() noexcept
    {
        SetFrozenAll(false);
        SetIgnoringPlayer(false);
        SetSpawnsBlocked(false);
        for (std::uint32_t index = 0; index < BrainCount; ++index)
            Forget(index);
    }

    void EnemyDirector::Frame()
    {
        for (std::uint32_t index = 0; index < BrainCount; index++)
        {
            black::AIBrain* const found = Brain(index);
            const black::Character* const body = found ? found->Body.Get() : nullptr;
            if (bodies[index] != body)
            {
                // Another character took the brain, and what was set for the one gone, or
                // against it, goes.
                bodies[index] = body;
                Forget(index);
                for (std::uint32_t other = 0; other < BrainCount; other++)
                {
                    if (forced[other] == static_cast<std::int32_t>(index))
                    {
                        forcedID[other].store(NoTarget, std::memory_order_relaxed);
                        forced[other] = NoTarget;
                    }
                }
            }
            if (!found || forced[index] == NoTarget)
            {
                continue;
            }
            black::Character* const prey = Victim(index, forced[index]);
            if (!prey || prey->LifeState != black::Character::Alive)
            {
                forcedID[index].store(NoTarget, std::memory_order_relaxed);
                forced[index] = NoTarget;
                continue;
            }
            forcedID[index].store(prey->TargetID, std::memory_order_relaxed);
            if (std::ranges::find(found->Targets, prey->TargetID, &black::TargetRecord::ID) == found->Targets.end())
            {
                Remember(*found, *prey);
            }
        }
        if (carried)
        {
            black::AIBrain* const found = Brain(*carried);
            const std::optional<CameraView> view = FreeCamera::GetView();
            if (!found || !view)
            {
                carried.reset();
                return;
            }
            std::array<float, 3> feet;
            for (std::size_t axis = 0; axis < feet.size(); axis++)
            {
                feet[axis] = view->Position[axis] + CarryDistance * view->Forward[axis];
            }
            feet[1] -= CarryHeight;
            placement.Move(*found->Body, feet, view->GetHeading() + std::numbers::pi_v<float>);
        }
    }

    std::uint32_t EnemyDirector::RemoveEnemies()
    {
        std::uint32_t removed = 0;
        for (std::uint32_t index = 0; index < BrainCount; index++)
        {
            if (black::AIBrain* const found = Brain(index); found && found->Type >= black::AIBrain::FirstEnemy && found->Remove == 0)
            {
                found->Remove = 1;
                removed++;
            }
        }
        return removed;
    }

    bool EnemyDirector::IsFrozen(std::uint32_t index) const noexcept
    {
        return index < BrainCount && (frozen.load(std::memory_order_relaxed) & Bit(index)) != 0;
    }

    bool EnemyDirector::SetFrozen(std::uint32_t index, bool freeze)
    {
        if (!Brain(index))
        {
            return false;
        }
        if (freeze)
        {
            frozen.fetch_or(Bit(index), std::memory_order_relaxed);
        }
        else
        {
            frozen.fetch_and(~Bit(index), std::memory_order_relaxed);
        }
        return true;
    }

    std::int32_t EnemyDirector::ForcedTarget(std::uint32_t index) const noexcept
    {
        return index < BrainCount ? forced[index] : NoTarget;
    }

    black::Character* EnemyDirector::Victim(std::uint32_t attacker, std::int32_t other) const noexcept
    {
        black::Character* found = nullptr;
        if (other == PlayerTarget)
        {
            found = PlayerDirector::GetPlayer();
        }
        else if (other >= 0 && static_cast<std::uint32_t>(other) != attacker)
        {
            const black::AIBrain* const prey = TargetBrain(static_cast<std::uint32_t>(other));
            found = prey ? prey->Body.Get() : nullptr;
        }
        return found && found->TargetID >= 0 ? found : nullptr;
    }

    bool EnemyDirector::Remember(black::AIBrain& brain, black::Character& victim)
    {
        if (!black::AIBrain::Remember)
        {
            return false;
        }
        // The brain refuses a target of its own group: the victim leaves it for the call.
        const std::uint32_t group = victim.Group;
        if (group == brain.Body->Group)
        {
            victim.Group = group ^ 1u;
        }
        const std::int32_t taken = black::AIBrain::Remember(GPointer<std::array<black::TargetRecord, 3>>::Of(&brain.Targets), victim.TargetID, 1);
        victim.Group = group;
        return taken >= 0;
    }

    bool EnemyDirector::SetTarget(std::uint32_t index, std::int32_t other)
    {
        black::AIBrain* const found = Brain(index);
        if (!found)
        {
            return false;
        }
        forcedID[index].store(NoTarget, std::memory_order_relaxed);
        forced[index] = NoTarget;
        if (other == NoTarget)
        {
            return true;
        }
        black::Character* const prey = Victim(index, other);
        if (!prey)
        {
            return false;
        }
        forcedID[index].store(prey->TargetID, std::memory_order_relaxed);
        forced[index] = other;
        return Remember(*found, *prey);
    }

    std::vector<EnemySpawn> EnemyDirector::GetSpawns()
    {
        std::vector<EnemySpawn> result;
        const black::MissionObjects* const objects = PlayerDirector::GetPlayer() ? black::MissionObjects::Get() : nullptr;
        if (objects)
        {
            for (std::uint32_t index = 0; index < objects->SpawnCount; ++index)
            {
                if (const black::CharacterSpawn* const point = FindSpawn(index))
                {
                    result.push_back({ index, black::AIBrain::FirstEnemy + point->Definition->Kind - black::CharacterDefinition::FirstEnemy });
                }
            }
        }
        return result;
    }

    std::optional<std::uint32_t> EnemyDirector::Spawn(std::uint32_t source)
    {
        const black::Character* const player = PlayerDirector::GetPlayer();
        const std::optional<CameraView> view = FreeCamera::GetView();
        if (!player || !view)
        {
            return std::nullopt;
        }
        const float height = camera.IsFlying() ? view->Position[1] - EyeHeight : player->Position[1];
        return SpawnAt(source, view->Ahead(BringDistance, height), view->GetHeading() + std::numbers::pi_v<float>);
    }

    std::optional<std::uint32_t> EnemyDirector::SpawnAt(std::uint32_t source, const std::array<float, 3>& feet, float heading)
    {
        const black::CharacterSpawn* const point = FindSpawn(source);
        if (!point || !ValidPose(feet, heading))
        {
            return std::nullopt;
        }
        black::AIManager* const manager = black::AIManager::Current ? black::AIManager::Get() : nullptr;
        const black::CharacterPool* const pool = black::CharacterPool::Get();
        if (!manager || !manager->Free || !pool || pool->Count >= pool->Capacity)
        {
            return std::nullopt;
        }
        summoning.store(true, std::memory_order_relaxed);
        const GPointer<black::Character> actor = black::CharacterSpawn::Create(point->Object.Links.As<void>(), point->Object.LinkCount, point->Group, point->Tag, GPointer<std::uint32_t>::Of(&manager->SpawnContext), point->Definition, point->Data, point->Order[0], point->Order[1]);
        summoning.store(false, std::memory_order_relaxed);
        black::AIBrain* const brain = actor ? actor->Brain.Get() : nullptr;
        if (!brain || brain->Body != actor || Brain(brain->Index) != brain)
        {
            return std::nullopt;
        }
        const std::uint32_t index = brain->Index;
        Forget(index);
        bodies[index] = actor.Get();
        if (!placement.Move(*actor, feet, heading))
        {
            brain->Remove = 1;
            return std::nullopt;
        }
        return index;
    }

    bool EnemyDirector::Move(std::uint32_t index, const std::array<float, 3>& feet, float heading)
    {
        black::AIBrain* const found = Brain(index);
        return found && !found->Remove && ValidPose(feet, heading) && placement.Move(*found->Body, feet, heading);
    }

    bool EnemyDirector::Bring(std::uint32_t index)
    {
        black::AIBrain* const found = Brain(index);
        const black::Character* const player = PlayerDirector::GetPlayer();
        const std::optional<CameraView> view = FreeCamera::GetView();
        if (!found || !player || !view)
        {
            return false;
        }
        const float height = camera.IsFlying() ? view->Position[1] - EyeHeight : player->Position[1];
        return placement.Move(*found->Body, view->Ahead(BringDistance, height), view->GetHeading() + std::numbers::pi_v<float>);
    }

    bool EnemyDirector::Visit(std::uint32_t index)
    {
        const black::AIBrain* const found = Brain(index);
        black::Character* const player = PlayerDirector::GetPlayer();
        const std::optional<CameraView> view = FreeCamera::GetView();
        if (!found || !player || !view)
        {
            return false;
        }
        camera.SetFlying(false);
        const std::array<float, 4>& at = found->Body->Position;
        const float length = std::max(0.001f, std::hypot(view->Forward[0], view->Forward[2]));
        const std::array<float, 3> feet = { at[0] - VisitDistance * view->Forward[0] / length, at[1], at[2] - VisitDistance * view->Forward[2] / length };
        return placement.Move(*player, feet, view->GetHeading());
    }

    bool EnemyDirector::Heal(std::uint32_t index)
    {
        black::AIBrain* const found = Brain(index);
        if (!found || found->Body->LifeState != black::Character::Alive)
        {
            return false;
        }
        found->Body->Health = FullHealth;
        return true;
    }

    bool EnemyDirector::Remove(std::uint32_t index)
    {
        black::AIBrain* const found = Brain(index);
        if (!found)
        {
            return false;
        }
        found->Remove = 1;
        return true;
    }

    bool EnemyDirector::Arm(std::uint32_t index, std::uint32_t weapon)
    {
        black::AIBrain* const found = Brain(index);
        const black::WeaponDatabase* const database = black::WeaponDatabase::Current ? black::WeaponDatabase::Get() : nullptr;
        const black::WeaponDefinition* const definition = database ? database->Definition(weapon) : nullptr;
        if (!found || !definition || !black::Character::SetWeaponModel || !black::WeaponInstance::Release || !black::WeaponInstance::Initialize)
        {
            return false;
        }
        const GPointer<black::Character> body = found->Body;
        const GPointer<black::WeaponInstance> held = body->Carried.Weapon;
        black::CharacterAttachments* const attachments = body->Attachments.Get();
        if (!held || !attachments)
        {
            return false;
        }
        // A pickup or another character can put a model in the level without
        // its shooting sounds. Resolve both before the instance binds its slot.
        GetRuntime().GetMissionTools().GetWeapons().Require(definition->Name);
        if (held->ID == weapon)
        {
            if (held->Primary && black::WeaponSound::Bind)
            {
                const auto sound = held->Primary->Sound;
                if (sound && sound->Claimed && !sound->Definition)
                    black::WeaponSound::Bind(0, sound, definition->Name, found->Type);
            }
            return true;
        }
        // As the game's swap (0x1E88B9): the model first, which shows whether the level has
        // it; then the instance, given back and made the other weapon in place.
        const GPointer<const void> model = attachments->Weapon;
        black::Character::SetWeaponModel(body, definition->Name);
        if (attachments->Weapon == model)
        {
            return false;
        }
        black::WeaponInstance::Release(held);
        black::WeaponInstance::Initialize(weapon, body, held, 0);
        Logger::Info("debug: brain {} armed with weapon {}", index, weapon);
        return true;
    }

    bool EnemyDirector::SetCarried(std::optional<std::uint32_t> index)
    {
        if (index && !Brain(*index))
        {
            return false;
        }
        carried = index;
        return true;
    }
}
