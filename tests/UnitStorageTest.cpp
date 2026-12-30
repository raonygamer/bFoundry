#include <foundry/fixes/UnitResidency.hpp>
#include <foundry/fixes/detail/UnitDispatch.hpp>
#include <foundry/fixes/detail/UnitStorage.hpp>

#include <bjit/guest/Machine.hpp>
#include <runner/tests/Suite.hpp>

namespace
{
    using black::LevelArena;
    using black::UnitSlot;
    using foundry::GAllocation;
    using foundry::GPointer;
    using foundry::fixes::UnitResidency;
    using foundry::fixes::detail::ScriptTables;
    using foundry::fixes::detail::UnitStorage;
    using runner::tests::Suite;

    /// The replacement preserves final byte, alignment and flags, and has no old cursors.
    void Arenas()
    {
        bjit::guest::Machine machine;
        GAllocation original;
        RUNNER_CHECK(original.ReservePhysical(machine, 16384));
        if (!original)
        {
            return;
        }
        LevelArena first = {};
        first.Enabled = 1;
        first.Alignment = 128;
        first.Base = first.Storage = GPointer<std::byte>(original.GetAddress());
        first.Top = first.Base + 384;
        first.Last = first.Base + 256;
        first.End = first.Base + 8195;
        const auto second = UnitStorage::Place(first, first.Base + 8320, 8064);
        RUNNER_CHECK(UnitStorage::Size(first) == 8195);
        RUNNER_CHECK(UnitStorage::Size(second) == 8064);

        UnitStorage fresh = {};
        GAllocation allocation;
        RUNNER_CHECK(fresh.Reserve(allocation, machine, first, second));
        if (!allocation)
        {
            return;
        }
        RUNNER_CHECK(fresh.Geometry.Base != first.Base && fresh.Geometry.Base.GetAddress() == allocation.GetAddress());
        RUNNER_CHECK(UnitStorage::Size(fresh.Geometry) == 8195 && fresh.Geometry.End <= fresh.Stage.Base);
        RUNNER_CHECK(UnitStorage::Size(fresh.Stage) == 8064 && !(fresh.Stage.Base.GetAddress() % 128));
        RUNNER_CHECK(fresh.Stage.End.GetAddress() == allocation.GetAddress() + allocation.GetSize());
        RUNNER_CHECK(fresh.Geometry.Top == fresh.Geometry.Base && fresh.Stage.Top == fresh.Stage.Base);
        RUNNER_CHECK(!fresh.Geometry.Last && !fresh.Stage.Last);
        RUNNER_CHECK(fresh.Geometry.Storage == fresh.Geometry.Base && fresh.Stage.Storage == fresh.Stage.Base);
        RUNNER_CHECK(first.Top == first.Base + 384 && first.Last == first.Base + 256);
        RUNNER_CHECK(first.Alignment == fresh.Geometry.Alignment && second.Alignment == fresh.Stage.Alignment);
        const auto address = fresh.Geometry.Base;
        RUNNER_CHECK(!fresh.Reserve(allocation, machine, first, second));
        RUNNER_CHECK(address == fresh.Geometry.Base);
        allocation.Reset();

        auto invalid = first;
        invalid.Enabled = 0;
        RUNNER_CHECK(!fresh.Reserve(allocation, machine, first, invalid));
        invalid = first;
        invalid.Top = first.Base - 1;
        RUNNER_CHECK(!fresh.Reserve(allocation, machine, invalid, second));
        invalid.Top = first.End + 1;
        RUNNER_CHECK(!fresh.Reserve(allocation, machine, first, invalid));
        invalid.Top = invalid.End = first.Base;
        RUNNER_CHECK(!fresh.Reserve(allocation, machine, invalid, second));
        invalid.Base = invalid.Top = GPointer<std::byte>(128);
        invalid.End = GPointer<std::byte>(UINT32_MAX);
        RUNNER_CHECK(!fresh.Reserve(allocation, machine, invalid, second));
        RUNNER_CHECK(!allocation && address == fresh.Geometry.Base);
    }

    /// Retiring a bank retains the unit's patch table and wind parameters independently
    /// of the next file, without resubmitting a previous frame or reviving the script.
    void Scenery()
    {
        UnitSlot source = {};
        source.Resident = 3;
        source.Requested = 5;
        source.Bank = 1;
        source.Geometry = GPointer<black::UnitGeometry>(0x1000);
        source.Stage = GPointer<black::StageData>(0x2000);
        source.Triggers = GPointer<GPointer<black::AreaTrigger>>(0x3000);
        source.Grass.Data = GPointer<void>(0x1100);
        source.Grass.Patches = GPointer<GPointer<void>>(0x1200);
        source.Grass.Definition = source.Grass.Data;
        source.Grass.WindSpeed = 1.5f;
        source.Grass.VisibleCount = 17;

        UnitSlot retained = {};
        UnitStorage::Keep(source, retained);
        RUNNER_CHECK(source.Grass.VisibleCount == 17 && source.Requested == 5);
        source = {};
        RUNNER_CHECK(retained.State == UnitSlot::Ready && retained.Active && retained.Bank == 1);
        RUNNER_CHECK(retained.Requested == 3 && retained.Resident == 3);
        RUNNER_CHECK(!retained.Stage && !retained.Triggers);
        RUNNER_CHECK(retained.Geometry.GetAddress() == 0x1000);
        RUNNER_CHECK(retained.Grass.Data.GetAddress() == 0x1100 && retained.Grass.Definition == retained.Grass.Data);
        RUNNER_CHECK(retained.Grass.Patches.GetAddress() == 0x1200);
        RUNNER_CHECK(retained.Grass.WindSpeed == 1.5f && !retained.Grass.VisibleCount);
    }

    /// Placed effects are transferred once, in place, only when every record fits
    /// in the outgoing geometry. An unrelated active unit keeps its own entry.
    void Placements()
    {
        using black::PlacedEffect;
        using black::UnitEffects;
        LevelArena arena = {};
        arena.Enabled = 1;
        arena.Base = GPointer<std::byte>(0x1000);
        arena.Top = arena.Base + 4 * sizeof(PlacedEffect);
        arena.End = arena.Top + 2048;
        const auto instances = arena.Base.As<const PlacedEffect>() + 1;
        std::array<UnitEffects, 2> entries = {};
        entries[0].Instances = GPointer<const PlacedEffect>(0x5000);
        entries[0].Count = 2;
        entries[1].Instances = instances;
        entries[1].Count = 4;
        UnitEffects retained = {};
        RUNNER_CHECK(!UnitStorage::KeepEffects(entries, nullptr, arena, retained));
        RUNNER_CHECK(!UnitStorage::KeepEffects(entries, entries[0].Instances, arena, retained));
        RUNNER_CHECK(!UnitStorage::KeepEffects(entries, instances, arena, retained));
        RUNNER_CHECK(!retained.Instances && entries[1].Instances == instances && entries[1].Count == 4);
        entries[1].Count = 0;
        RUNNER_CHECK(!UnitStorage::KeepEffects(entries, instances, arena, retained));
        entries[1].Count = 3;
        RUNNER_CHECK(UnitStorage::KeepEffects(entries, instances, arena, retained));
        RUNNER_CHECK(retained.Instances == instances && retained.Count == 3);
        RUNNER_CHECK(entries[0].Instances.GetAddress() == 0x5000 && entries[0].Count == 2);
        RUNNER_CHECK(!entries[1].Instances && !entries[1].Count);
        entries[1] = entries[0];
        RUNNER_CHECK(!UnitStorage::KeepEffects(entries, instances, arena, retained));
        RUNNER_CHECK(retained.Instances == instances && retained.Count == 3);
    }

    /// A restart, debug replacement or unload must leave the title's cleanup intact.
    void Handover()
    {
        bjit::guest::Machine machine;
        GAllocation allocation;
        RUNNER_CHECK(allocation.Reserve(machine, sizeof(black::MissionDefinition)));
        if (!allocation)
        {
            return;
        }
        black::World world = {};
        world.Definition = GPointer<black::MissionDefinition>(allocation.GetAddress());
        world.Level = 1;
        world.LoadState = UnitSlot::Ready;
        world.UnloadState = 0x1D;
        world.Definition->UnitCount = UINT8_MAX;
        const auto view = UnitResidency::Capture(world);
        RUNNER_CHECK(view.GetSize() == world.Slots.size());
        RUNNER_CHECK(&view[0] == &world.Slots[0] && &view[1] == &world.Slots[1]);
        RUNNER_CHECK(!view.GetGeneration(0) && !view.GetGeneration(2));
        foundry::fixes::detail::UnitGeneration generation;
        const auto first = generation.Get(0);
        const auto second = generation.Get(1);
        RUNNER_CHECK(first && second && first != second && generation.Get(0) == first);
        generation.Banks[0] = 0;
        RUNNER_CHECK(generation.Get(0) > second && generation.Get(1) == second);
        RUNNER_CHECK(!UnitResidency::IsEnabled(world));
        RUNNER_CHECK(UnitResidency::GetRetained(world).empty());
        RUNNER_CHECK(UnitResidency::GetRetainedEffects(world).empty());
        RUNNER_CHECK(!UnitResidency::GetStart(world, 1));
        RUNNER_CHECK(!UnitResidency::IsResident(world, -1));
        for (std::uint8_t parity = 0; parity <= 1; ++parity)
        {
            world.Definition->Flags = parity;
            for (world.Unit = 2; world.Unit <= world.Definition->UnitCount; ++world.Unit)
            {
                const auto current = world.GetSlot();
                auto& next = world.Slots[current];
                auto& old = world.Slots[1 - current];
                next.Bank = static_cast<std::uint8_t>(current);
                next.State = UnitSlot::Ready;
                next.Requested = next.Resident = world.Unit;
                next.Active = 1;
                old.Bank = static_cast<std::uint8_t>(1 - current);
                old.State = UnitSlot::Ready;
                old.Resident = world.Unit - 1;
                old.Requested = world.Unit == world.Definition->UnitCount ? -1 : world.Unit + 1;
                old.Active = 1;
                RUNNER_CHECK(UnitStorage::Retiring(world, old));
                RUNNER_CHECK(!UnitStorage::Retiring(world, next));
                RUNNER_CHECK(UnitResidency::IsResident(world, next.Resident));
                RUNNER_CHECK(UnitResidency::IsResident(world, old.Resident));
                world.UnloadState = 0x1E;
                RUNNER_CHECK(!UnitStorage::Retiring(world, old));
                world.UnloadState = 0x1D;
                old.Active = 0;
                RUNNER_CHECK(!UnitStorage::Retiring(world, old));
                RUNNER_CHECK(!UnitResidency::IsResident(world, old.Resident));
                old.Active = 1;
                next.Active = 0;
                RUNNER_CHECK(!UnitStorage::Retiring(world, old));
                next.Active = 1;
                old.Requested = old.Resident;
                RUNNER_CHECK(!UnitStorage::Retiring(world, old));
            }
        }
    }

    /// Lists use the first available side independently. The prop counts are
    /// stored earlier than the corresponding effect counts.
    void Scripts()
    {
        LevelArena arena = {};
        arena.Enabled = 1;
        arena.Base = GPointer<std::byte>(0x1000);
        arena.Top = arena.Base + 0x800;
        arena.End = arena.Base + 0x1000;
        UnitSlot source = {};
        source.Triggers = GPointer<GPointer<black::AreaTrigger>>(0x1000);
        source.Lists.Logic[0] = black::UnitLists::List(0x1080);
        source.Lists.Logic[1] = black::UnitLists::List(0x1100);
        source.Lists.Spawns = GPointer<GPointer<black::CharacterSpawn>>(0x1200);
        source.Lists.Props = black::UnitLists::List(0x1300);
        source.Lists.Effects[1] = black::UnitLists::List(0x1400);
        source.Volumes = black::UnitLists::List(0x1500);
        source.Lists.Orders = black::UnitLists::List(0x17F8);

        black::MissionObjects current = {};
        current.Triggers = { source.Triggers, GPointer<GPointer<black::AreaTrigger>>(0x3000) };
        current.TriggerCounts = { 7, 3 };
        current.Logic[0][1] = source.Lists.Logic[1];
        current.LogicCounts[0][1] = 4;
        current.Logic[1][0] = source.Lists.Logic[0];
        current.LogicCounts[1][0] = 5;
        current.Spawns = GPointer<GPointer<black::CharacterSpawn>>(0x3100);
        current.SpawnCount = 8;
        current.OtherSpawns = source.Lists.Spawns;
        current.OtherSpawnCount = 10;
        current.Props[1] = source.Lists.Props;
        current.PropCounts[1] = 57;
        current.OtherEffects[0][1] = source.Lists.Effects[1];
        current.OtherEffectCounts[0][1] = 11;
        current.Other[1][1] = source.Volumes;
        current.OtherCounts[1][1] = 3;
        current.Other[2][0] = source.Lists.Orders;
        current.OtherCounts[2][0] = 2;
        ScriptTables split;
        RUNNER_CHECK(split.Split(current, source, arena));
        const auto& earlier = split.Earlier;
        const auto& regular = split.Regular;
        RUNNER_CHECK(current.Triggers[0] && current.OtherSpawns && current.PropCounts[1] == 57);
        RUNNER_CHECK(earlier.Triggers[0] == source.Triggers && earlier.TriggerCounts[0] == 7);
        RUNNER_CHECK(!regular.Triggers[0] && !regular.TriggerCounts[0] && regular.Triggers[1] == current.Triggers[1]);
        RUNNER_CHECK(earlier.LogicCounts[0][1] == 4 && earlier.LogicCounts[1][0] == 5);
        RUNNER_CHECK(regular.Spawns == current.Spawns && regular.SpawnCount == 8 && !earlier.Spawns);
        RUNNER_CHECK(earlier.OtherSpawns == current.OtherSpawns && earlier.OtherSpawnCount == 10 && !regular.OtherSpawns);
        RUNNER_CHECK(earlier.PropCounts[1] == 57 && earlier.OtherEffectCounts[0][1] == 11);
        RUNNER_CHECK(earlier.Other[1][1] == source.Volumes && earlier.Other[2][0] == source.Lists.Orders);

        auto invalid = current;
        invalid.OtherCounts[2][0] = 3;
        RUNNER_CHECK(!split.Split(invalid, source, arena));
        invalid = current;
        invalid.OtherSpawns = nullptr;
        RUNNER_CHECK(!split.Split(invalid, source, arena));
        invalid = current;
        invalid.Triggers[1] = source.Triggers;
        RUNNER_CHECK(!split.Split(invalid, source, arena));
        invalid = current;
        invalid.Effects[0] = black::UnitLists::List(0x1600);
        RUNNER_CHECK(!split.Split(invalid, source, arena));
        arena.Enabled = 0;
        RUNNER_CHECK(!split.Split(current, source, arena));
    }

    const Suite Storage(BRUNNER_TEST_NAME, "arenas", Arenas);            ///< Checked ranges and paired ownership.
    const Suite ScriptsByAddress(BRUNNER_TEST_NAME, "scripts", Scripts); ///< Exact registrations and mixed list order.
    const Suite Effects(BRUNNER_TEST_NAME, "placements", Placements);    ///< Transfer boundaries and ownership of persistent effects.
    const Suite Grass(BRUNNER_TEST_NAME, "scenery", Scenery);            ///< Live geometry without script or draw-list reuse.
    const Suite Transition(BRUNNER_TEST_NAME, "handover", Handover);     ///< Both slot orders through all representable units.
}
