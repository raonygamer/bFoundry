#include <foundry/debug/UnitDirector.hpp>

#include <foundry/debug/MissionTools.hpp>
#include <foundry/fixes/UnitResidency.hpp>

#include <numbers>
#include <utility>

namespace foundry::debug
{
    namespace
    {
        /// @param world Ready world.
        /// @param unit Requested destination.
        /// @return True for a valid unit number in this mission.
        bool ValidUnit(const black::World* world, int unit)
        {
            return world && unit >= 1 && unit <= world->Definition->UnitCount;
        }

        /// @param world Ready world.
        /// @param target Unit to load or -1 for an empty spare.
        /// @return Whether the loader accepted the request.
        bool Request(black::World& world, int target)
        {
            auto& slot = world.Slots[1 - world.GetSlot()];
            if (world.Transition || slot.Active || !slot.IsSettled() || slot.Requested == target)
                return false;
            if (slot.Resident > 0 && !black::UnitSlot::Release(GPointer<black::UnitSlot>::Of(&slot)))
                return false;
            slot.Requested = target;
            return true;
        }
    }

    UnitDirector::UnitDirector(CharacterPlacement& mover, CollisionScene& fixtures) :
        placement(mover),
        scene(fixtures)
    {
    }

    void UnitDirector::Install(HookGroup& hooks)
    {
        using black::World;
        if (!World::Advance || !World::ActivateNext || !black::UnitSlot::Release)
            return;
        hooks.HookFunction(World::ActivateNext, [this](auto& original, GPointer<World> world, int current)
        {
            if (changed && world.Get() == changed && current == world->Unit && !Restore(*world))
                return false;
            return original(world, current);
        });
        hooks.HookFunction(World::Advance, [this](auto& original, GPointer<World> world, int next)
        {
            if (changed && world.Get() == changed && next == world->Unit + 1 && !Restore(*world))
            {
                deferred = next;
                return;
            }
            original(world, next);
        });
        installed = true;
    }

    bool UnitDirector::Restore(black::World& world)
    {
        if (MissionTools::GetReadyWorld() != &world)
            return false;
        const int next = world.Unit + 1;
        auto& spare = world.Slots[1 - world.GetSlot()];
        if (next > world.Definition->UnitCount || (spare.Resident == next && spare.IsSettled()))
        {
            changed = nullptr;
            return true;
        }
        if (!visiting)
            Request(world, next);
        return false;
    }

    void UnitDirector::Frame()
    {
        if (!changed && !visiting)
            return;
        auto* world = MissionTools::GetReadyWorld();
        if (!world || (changed && changed != world))
        {
            changed = nullptr;
            visiting = 0;
            deferred = 0;
            return;
        }
        if (visiting == world->Unit)
            visiting = 0;
        if (deferred && Restore(*world))
        {
            const auto next = std::exchange(deferred, 0);
            if (next == world->Unit + 1)
                black::World::Advance(GPointer<black::World>::Of(world), next);
        }
    }

    bool UnitDirector::Stream(int unit, bool load)
    {
        auto* world = MissionTools::GetReadyWorld();
        if (!installed || visiting || deferred || !ValidUnit(world, unit) || (world->Unit % 2) == (unit % 2))
            return false;
        if ((load && fixes::UnitResidency::IsResident(*world, unit)) || (!load && world->Slots[1 - world->GetSlot()].Resident != unit))
            return false;
        if (!Request(*world, load ? unit : -1))
            return false;
        changed = world;
        return true;
    }

    bool UnitDirector::Teleport(int unit)
    {
        auto* world = MissionTools::GetReadyWorld();
        if (!ValidUnit(world, unit) || world->Transition || scene.IsActive())
            return false;
        const auto move = [&](const std::array<float, 4>& pose)
        {
            return placement.Move(world->Local, { pose[0], pose[1], pose[2] }, pose[3] * (std::numbers::pi_v<float> / 180.f));
        };
        if (const auto* start = fixes::UnitResidency::GetStart(*world, unit))
        {
            if (!move(*start))
                return false;
            visiting = 0;
            return true;
        }
        for (const auto& slot : world->Slots)
        {
            if (slot.State != black::UnitSlot::Ready || !slot.IsSettled() || slot.Resident != unit || !slot.Stage || !slot.Stage->Spawn)
                continue;
            if (!move(slot.Stage->Spawn->Placement))
                return false;
            visiting = unit == world->Unit ? 0 : unit;
            return true;
        }
        return false;
    }

    bool UnitDirector::Travel(int unit)
    {
        const auto* world = MissionTools::GetReadyWorld();
        if (!ValidUnit(world, unit) || !black::Mission::Restart || scene.IsActive())
            return false;
        scene.Clear();
        auto* game = black::Game::Get();
        game->NewMission = 1;
        black::Mission::Restart(GPointer<const char>());
        game->Stage = static_cast<std::uint8_t>(unit);
        return true;
    }
}
