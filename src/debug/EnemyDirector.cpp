#include <foundry/debug/EnemyDirector.hpp>

#include <foundry/black/AI.hpp>
#include <foundry/black/Character.hpp>
#include <foundry/black/Weapon.hpp>
#include <foundry/debug/CharacterPlacement.hpp>
#include <foundry/debug/FreeCamera.hpp>
#include <foundry/debug/PlayerDirector.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Logger.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace foundry::debug
{
    namespace
    {
        // Above any score the game gives, the points its scripts mark included.
        constexpr float ForcedScore = 1e7f;
        // The score the game gives no target at all.
        constexpr float IgnoredScore = -1000.f;
        // What the game gives a new character.
        constexpr float FullHealth = 100.f;
        constexpr float BringDistance = 6.f;
        constexpr float VisitDistance = 4.f;
        constexpr float CarryDistance = 5.f;
        // From a character's feet to the middle of its body, which the camera holds a carried
        // one by.
        constexpr float CarryHeight = 0.9f;

        constexpr std::array<std::string_view, 3> Squad = { "Matt", "Tom", "Cae" };
        constexpr std::array<std::string_view, 7> Enemies = { "Regular", "Soldier", "Shock", "Large", "Shield", "Commando", "Elite" };

        std::uint32_t bit(std::uint32_t index) noexcept
        {
            return 1u << index;
        }

        // The brain whose targets these are.
        black::AIBrain* owner(const std::array<black::TargetRecord, 3>* targets) noexcept
        {
            black::AIManager* const manager = black::AIManager::current ? black::AIManager::get() : nullptr;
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

    EnemyDirector::EnemyDirector(CharacterPlacement& placement, FreeCamera& camera) noexcept :
        m_Placement(placement),
        m_Camera(camera)
    {
        for (std::atomic<std::int32_t>& id : m_ForcedID)
        {
            id.store(NoTarget, std::memory_order_relaxed);
        }
        m_Forced.fill(NoTarget);
    }

    bool EnemyDirector::install(HookGroup& hooks)
    {
        if (!black::AIManager::current || !black::AIBrain::think || !black::TargetRecord::score)
        {
            Logger::warn("debug: AI commands disabled: brains not found");
            return false;
        }
        hooks.hookFunction(black::AIBrain::think, [this](auto& original, GPointer<black::AIBrain> found)
        {
            black::AIBrain& brain = *found;
            const bool frozen = m_FreezeAll.load(std::memory_order_relaxed) || (brain.Index < BrainCount && (m_Frozen.load(std::memory_order_relaxed) & bit(brain.Index)) != 0);
            // A character dying or leaving still needs its brain.
            if (!frozen || brain.Remove != 0 || !brain.Body || brain.Body->LifeState != black::Character::Alive)
            {
                original(found);
                return;
            }
            brain.Trigger = 0;
        });
        hooks.hookFunction(black::TargetRecord::score, [this](auto& original, GPointer<black::TargetRecord> record, GPointer<std::array<black::TargetRecord, 3>> targets)
        {
            original(record, targets);
            const black::AIBrain* const brain = owner(targets.get());
            if (!brain || record->ID < 0 || brain->Index >= BrainCount)
            {
                return;
            }
            if (record->ID == m_ForcedID[brain->Index].load(std::memory_order_relaxed))
            {
                record->Score += ForcedScore;
                return;
            }
            const black::Character* const player = m_IgnorePlayer.load(std::memory_order_relaxed) ? PlayerDirector::player() : nullptr;
            if (player && record->ID == player->TargetID)
            {
                record->Score = IgnoredScore;
            }
        });
        return true;
    }

    black::AIBrain* EnemyDirector::brain(std::uint32_t index) noexcept
    {
        black::AIManager* const manager = black::AIManager::current && PlayerDirector::player() ? black::AIManager::get() : nullptr;
        if (!manager || index >= BrainCount)
        {
            return nullptr;
        }
        black::AIBrain& found = manager->Brains[index];
        return found.running() ? &found : nullptr;
    }

    std::string_view EnemyDirector::characterName(std::uint32_t type) noexcept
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

    std::string_view EnemyDirector::firing(const black::AIBrain& brain) noexcept
    {
        const black::FiringBehaviour* const behaviour = brain.Behaviour.get();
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
        if (behaviour == &brain.Sniping)
        {
            return "sniping";
        }
        return "sweeping";
    }

    std::int32_t EnemyDirector::target(const black::AIBrain& brain) noexcept
    {
        if (brain.Selected < 0 || static_cast<std::size_t>(brain.Selected) >= brain.Targets.size())
        {
            return NoTarget;
        }
        const std::int32_t id = brain.Targets[static_cast<std::size_t>(brain.Selected)].ID;
        if (const black::Character* const player = PlayerDirector::player(); player && id == player->TargetID)
        {
            return PlayerTarget;
        }
        for (std::uint32_t other = 0; other < BrainCount; other++)
        {
            if (const black::AIBrain* const candidate = EnemyDirector::brain(other); candidate && candidate->Body->TargetID == id)
            {
                return static_cast<std::int32_t>(other);
            }
        }
        return PointTarget;
    }

    void EnemyDirector::forget(std::uint32_t index) noexcept
    {
        m_Frozen.fetch_and(~bit(index), std::memory_order_relaxed);
        m_ForcedID[index].store(NoTarget, std::memory_order_relaxed);
        m_Forced[index] = NoTarget;
        if (m_Carried == index)
        {
            m_Carried.reset();
        }
    }

    void EnemyDirector::frame()
    {
        for (std::uint32_t index = 0; index < BrainCount; index++)
        {
            black::AIBrain* const found = brain(index);
            const black::Character* const body = found ? found->Body.get() : nullptr;
            if (m_Bodies[index] != body)
            {
                // Another character took the brain, and what was set for the one gone, or
                // against it, goes.
                m_Bodies[index] = body;
                forget(index);
                for (std::uint32_t other = 0; other < BrainCount; other++)
                {
                    if (m_Forced[other] == static_cast<std::int32_t>(index))
                    {
                        m_ForcedID[other].store(NoTarget, std::memory_order_relaxed);
                        m_Forced[other] = NoTarget;
                    }
                }
            }
            if (!found || m_Forced[index] == NoTarget)
            {
                continue;
            }
            black::Character* const prey = victim(index, m_Forced[index]);
            if (!prey || prey->LifeState != black::Character::Alive)
            {
                m_ForcedID[index].store(NoTarget, std::memory_order_relaxed);
                m_Forced[index] = NoTarget;
                continue;
            }
            m_ForcedID[index].store(prey->TargetID, std::memory_order_relaxed);
            if (std::ranges::find(found->Targets, prey->TargetID, &black::TargetRecord::ID) == found->Targets.end())
            {
                remember(*found, *prey);
            }
        }
        if (m_Carried)
        {
            black::AIBrain* const found = brain(*m_Carried);
            const std::optional<CameraView> view = FreeCamera::view();
            if (!found || !view)
            {
                m_Carried.reset();
                return;
            }
            std::array<float, 3> feet;
            for (std::size_t axis = 0; axis < feet.size(); axis++)
            {
                feet[axis] = view->Position[axis] + CarryDistance * view->Forward[axis];
            }
            feet[1] -= CarryHeight;
            m_Placement.move(*found->Body, feet, view->heading() + std::numbers::pi_v<float>);
        }
    }

    std::uint32_t EnemyDirector::removeEnemies()
    {
        std::uint32_t removed = 0;
        for (std::uint32_t index = 0; index < BrainCount; index++)
        {
            if (black::AIBrain* const found = brain(index); found && found->Type >= black::AIBrain::FirstEnemy && found->Remove == 0)
            {
                found->Remove = 1;
                removed++;
            }
        }
        return removed;
    }

    bool EnemyDirector::frozen(std::uint32_t index) const noexcept
    {
        return index < BrainCount && (m_Frozen.load(std::memory_order_relaxed) & bit(index)) != 0;
    }

    bool EnemyDirector::setFrozen(std::uint32_t index, bool frozen)
    {
        if (!brain(index))
        {
            return false;
        }
        if (frozen)
        {
            m_Frozen.fetch_or(bit(index), std::memory_order_relaxed);
        }
        else
        {
            m_Frozen.fetch_and(~bit(index), std::memory_order_relaxed);
        }
        return true;
    }

    std::int32_t EnemyDirector::forcedTarget(std::uint32_t index) const noexcept
    {
        return index < BrainCount ? m_Forced[index] : NoTarget;
    }

    black::Character* EnemyDirector::victim(std::uint32_t attacker, std::int32_t other) const noexcept
    {
        black::Character* found = nullptr;
        if (other == PlayerTarget)
        {
            found = PlayerDirector::player();
        }
        else if (other >= 0 && static_cast<std::uint32_t>(other) != attacker)
        {
            const black::AIBrain* const prey = brain(static_cast<std::uint32_t>(other));
            found = prey ? prey->Body.get() : nullptr;
        }
        return found && found->TargetID >= 0 ? found : nullptr;
    }

    bool EnemyDirector::remember(black::AIBrain& brain, black::Character& victim)
    {
        if (!black::AIBrain::remember)
        {
            return false;
        }
        // The brain refuses a target of its own group: the victim leaves it for the call.
        const std::uint32_t group = victim.Group;
        if (group == brain.Body->Group)
        {
            victim.Group = group ^ 1u;
        }
        const std::int32_t taken = black::AIBrain::remember(GPointer<std::array<black::TargetRecord, 3>>::of(&brain.Targets), victim.TargetID, 1);
        victim.Group = group;
        return taken >= 0;
    }

    bool EnemyDirector::setTarget(std::uint32_t index, std::int32_t other)
    {
        black::AIBrain* const found = brain(index);
        if (!found)
        {
            return false;
        }
        m_ForcedID[index].store(NoTarget, std::memory_order_relaxed);
        m_Forced[index] = NoTarget;
        if (other == NoTarget)
        {
            return true;
        }
        black::Character* const prey = victim(index, other);
        if (!prey)
        {
            return false;
        }
        m_ForcedID[index].store(prey->TargetID, std::memory_order_relaxed);
        m_Forced[index] = other;
        return remember(*found, *prey);
    }

    bool EnemyDirector::bring(std::uint32_t index)
    {
        black::AIBrain* const found = brain(index);
        const black::Character* const player = PlayerDirector::player();
        const std::optional<CameraView> view = FreeCamera::view();
        if (!found || !player || !view)
        {
            return false;
        }
        const float height = m_Camera.flying() ? view->Position[1] - EyeHeight : player->Position[1];
        return m_Placement.move(*found->Body, view->ahead(BringDistance, height), view->heading() + std::numbers::pi_v<float>);
    }

    bool EnemyDirector::visit(std::uint32_t index)
    {
        const black::AIBrain* const found = brain(index);
        black::Character* const player = PlayerDirector::player();
        const std::optional<CameraView> view = FreeCamera::view();
        if (!found || !player || !view)
        {
            return false;
        }
        m_Camera.setFlying(false);
        const std::array<float, 4>& at = found->Body->Position;
        const float length = std::max(0.001f, std::hypot(view->Forward[0], view->Forward[2]));
        const std::array<float, 3> feet = { at[0] - VisitDistance * view->Forward[0] / length, at[1], at[2] - VisitDistance * view->Forward[2] / length };
        return m_Placement.move(*player, feet, view->heading());
    }

    bool EnemyDirector::heal(std::uint32_t index)
    {
        black::AIBrain* const found = brain(index);
        if (!found || found->Body->LifeState != black::Character::Alive)
        {
            return false;
        }
        found->Body->Health = FullHealth;
        return true;
    }

    bool EnemyDirector::remove(std::uint32_t index)
    {
        black::AIBrain* const found = brain(index);
        if (!found)
        {
            return false;
        }
        found->Remove = 1;
        return true;
    }

    bool EnemyDirector::arm(std::uint32_t index, std::uint32_t weapon)
    {
        black::AIBrain* const found = brain(index);
        const black::WeaponDatabase* const database = black::WeaponDatabase::current ? black::WeaponDatabase::get() : nullptr;
        const black::WeaponDefinition* const definition = database ? database->definition(weapon) : nullptr;
        if (!found || !definition || !black::Character::setWeaponModel || !black::WeaponInstance::release || !black::WeaponInstance::initialize)
        {
            return false;
        }
        const GPointer<black::Character> body = found->Body;
        const GPointer<black::WeaponInstance> held = body->Weapon;
        black::CharacterAttachments* const attachments = body->Attachments.get();
        if (!held || !attachments)
        {
            return false;
        }
        if (held->ID == weapon)
        {
            return true;
        }
        // As the game's swap (0x1E88B9): the model first, which shows whether the level has
        // it; then the instance, given back and made the other weapon in place.
        const GPointer<const void> model = attachments->Weapon;
        black::Character::setWeaponModel(body, definition->Name);
        if (attachments->Weapon == model)
        {
            return false;
        }
        black::WeaponInstance::release(held);
        black::WeaponInstance::initialize(weapon, body, held, 0);
        Logger::info("debug: brain {} armed with weapon {}", index, weapon);
        return true;
    }

    bool EnemyDirector::setCarried(std::optional<std::uint32_t> index)
    {
        if (index && !brain(*index))
        {
            return false;
        }
        m_Carried = index;
        return true;
    }
}
