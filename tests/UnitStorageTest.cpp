#include <foundry/black/AI.hpp>
#include <foundry/fixes/UnitResidency.hpp>
#include <foundry/fixes/detail/UnitAmbience.hpp>
#include <foundry/fixes/detail/UnitDispatch.hpp>
#include <foundry/fixes/detail/UnitNavigation.hpp>
#include <foundry/fixes/detail/UnitStorage.hpp>

#include <bjit/guest/Machine.hpp>
#include <runner/tests/Suite.hpp>

#include <memory>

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

    /// A spawn list stays with the title even when a second table is available.
    void ActorLifetime()
    {
        foundry::fixes::detail::UnitDispatch dispatch;
        UnitSlot source = {};
        source.Stage = GPointer<black::StageData>(0x2000);
        source.Lists.Spawns = GPointer<GPointer<black::CharacterSpawn>>(0x1200);
        UnitSlot destination = {};
        black::MissionObjects table = {};
        RUNNER_CHECK(!dispatch.Take(source, destination, table));
        RUNNER_CHECK(source.Stage && source.Lists.Spawns);
        RUNNER_CHECK(!destination.Stage && !destination.Lists.Spawns && !table.Spawns);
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

    /// The moved ticket, path and timer keep their identity across further
    /// handovers. An incomplete path or lack of room changes no live slots.
    void Ambience()
    {
        using black::AmbientEmitter;
        using black::AmbientPlacement;
        using black::AmbientPlayer;
        using foundry::fixes::detail::UnitAmbience;

        bjit::guest::Machine machine;
        GAllocation storage;
        RUNNER_CHECK(storage.Reserve(machine, sizeof(AmbientPlayer) + 3 * sizeof(AmbientPlacement)));
        if (!storage)
            return;
        const GPointer<AmbientPlayer> player(storage.GetAddress());
        std::construct_at(player.Get());
        const auto points = (player + 1).As<AmbientPlacement>();
        for (std::size_t i = 0; i < 3; ++i)
            std::construct_at((points + i).Get());
        points[0].Path = points[1].Path = 18;
        points[1].Point = 1;
        points[2].Path = -1;

        LevelArena first = {};
        first.Enabled = 1;
        first.Base = points.As<std::byte>();
        first.Top = (points + 1).As<std::byte>();
        first.End = (points + 2).As<std::byte>();
        auto stage = UnitStorage::Place(first, first.End, sizeof(AmbientPlacement));
        stage.Top = stage.End;
        player->Dictionary = GPointer<const black::SoundDictionary>(0x8000);
        player->Random = { 10, 20 };
        player->Used[0] = player->Used[4] = player->Used.back() = 1;
        auto& path = player->Emitters[0];
        path.Definition = points;
        path.State = 5;
        path.Point = 1;
        path.Remaining = 1.75f;
        path.Ticket.Entry = GPointer<void>(0x9000);
        path.Ticket.Generation = 42;
        player->Emitters.back().Definition = points + 1;
        auto& adjacent = player->Emitters[4];
        adjacent.Definition = points + 2;
        adjacent.Ticket.Entry = GPointer<void>(0x1000);

        UnitAmbience sounds;
        RUNNER_CHECK(!sounds.Capture(machine, player, first, 2));
        first.Top = first.End;
        RUNNER_CHECK(!sounds.Capture(machine, player, first, 0));
        RUNNER_CHECK(sounds.GetPlayers().empty() && player->Used[0] && path.Ticket.Generation == 42);
        RUNNER_CHECK(sounds.Capture(machine, player, first, 2));
        const auto captured = sounds.GetPlayers();
        RUNNER_CHECK(captured.size() == 1);
        if (captured.empty())
            return;
        const auto& moved = captured.front();
        RUNNER_CHECK(moved.Dictionary == player->Dictionary && moved.Random == player->Random);
        RUNNER_CHECK(moved.Used[0] && moved.Used.back() && !moved.Used[4]);
        RUNNER_CHECK(moved.Emitters[0].Remaining == 1.75f && moved.Emitters[0].Point == 1 && moved.Emitters[0].State == 5);
        RUNNER_CHECK(moved.Emitters[0].Ticket.Entry.GetAddress() == 0x9000 && moved.Emitters[0].Ticket.Generation == 42);
        RUNNER_CHECK(!moved.Emitters[4].Ticket.Entry && !moved.Emitters[4].Definition);
        RUNNER_CHECK(!player->Used[0] && !player->Used.back() && player->Used[4] && adjacent.Ticket.Entry.GetAddress() == 0x1000);
        RUNNER_CHECK(path.State == AmbientEmitter::Stopped && !path.Ticket.Entry && !path.Definition);
        RUNNER_CHECK(sounds.Capture(machine, player, first, 2) && sounds.GetPlayers().size() == 1);

        player->Used.fill(1);
        for (auto& emitter : player->Emitters)
            emitter.Definition = points + 2;
        player->Dictionary = nullptr;
        RUNNER_CHECK(!sounds.Capture(machine, player, stage, 2));
        player->Dictionary = moved.Dictionary;
        RUNNER_CHECK(sounds.Capture(machine, player, stage, 2));
        const auto all = sounds.GetPlayers();
        RUNNER_CHECK(all.size() == 2 && all.data() == &moved);
        if (all.size() == 2)
        {
            RUNNER_CHECK(all[1].Used[0] && all[1].Used.back() && all[1].Emitters[4].Ticket.Entry.GetAddress() == 0x1000);
            RUNNER_CHECK(moved.Emitters[0].Ticket.Generation == 42);
        }
        player->Used[0] = 1;
        path.Definition = points + 2;
        RUNNER_CHECK(!sounds.Capture(machine, player, stage, 2) && player->Used[0] && path.Definition == points + 2);
    }

    /// Only a graph covering both endpoints may serve a queued movement.
    void Navigation()
    {
        using black::NavigationBank;
        using black::NavigationGraph;
        using black::NavigationNode;
        using black::NavigationRequest;
        using foundry::fixes::detail::UnitNavigation;

        struct Fixture
        {
            black::AIManager Manager;
            black::NavigationLinks Links;
            NavigationRequest Request;
            NavigationRequest Replacement;
            NavigationBank Bank;
            NavigationGraph Current;
            std::array<NavigationNode, 2> Nearby;
            NavigationGraph Earlier;
            std::array<NavigationNode, 2> Nodes;
            std::array<std::uint8_t, 2> Regions;
            std::array<std::uint64_t, 64> Masks;
        };

        bjit::guest::Machine machine;
        GAllocation storage;
        RUNNER_CHECK(storage.Reserve(machine, sizeof(Fixture)));
        if (!storage)
            return;
        const GPointer<Fixture> fixture(storage.GetAddress());
        auto& data = *std::construct_at(fixture.Get());
        auto& manager = data.Manager;
        auto& bank = data.Bank;
        auto& request = data.Request;
        manager.Selected = GPointer<NavigationBank>::Of(&bank);
        manager.Links = GPointer<black::NavigationLinks>::Of(&data.Links);
        manager.Request = GPointer<NavigationRequest>::Of(&request);
        bank.Graph = GPointer<NavigationGraph>::Of(&data.Earlier);
        bank.Grid = GPointer<void>::Of(&data.Earlier);
        bank.Regions = GPointer<const std::uint8_t>::Of(data.Regions.data());
        bank.Reachable = GPointer<const std::uint64_t>::Of(data.Masks.data());
        bank.Selected = 1;
        bank.Count = data.Current.Count = data.Earlier.Count = 2;
        data.Current.Nodes = GPointer<const NavigationNode>::Of(data.Nearby.data());
        data.Earlier.Nodes = GPointer<const NavigationNode>::Of(data.Nodes.data());
        data.Nodes[0].Position = { 0.f, .8f, 0.f };
        data.Nodes[1].Position = { 12.f, .8f, 0.f };
        data.Nearby[0].Position = { 6.f, .8f, 0.f };
        data.Nearby[1].Position = data.Nodes[1].Position;
        LevelArena arena = {};
        arena.Enabled = 1;
        arena.Base = bank.Graph.As<std::byte>();
        arena.Top = arena.End = (fixture + 1).As<std::byte>();
        UnitNavigation paths;
        data.Links.Counts[0] = 1;
        RUNNER_CHECK(!paths.Capture(machine, manager, arena, 1));
        data.Links.Counts[0] = 0;
        RUNNER_CHECK(paths.Capture(machine, manager, arena, 1));
        RUNNER_CHECK(!paths.Capture(machine, manager, arena, 1));
        request.State = NavigationRequest::StartSearch;
        request.Goal[0] = 12.f;
        RUNNER_CHECK(!paths.Select(manager));
        bank.Graph = GPointer<NavigationGraph>::Of(&data.Current);
        const auto earlier = paths.Select(manager);
        RUNNER_CHECK(earlier && earlier->Graph.Get() == &data.Earlier && manager.Selected->Graph.Get() == &data.Current);
        request.State = NavigationRequest::GoalSearch;
        request.From = data.Current.Nodes;
        RUNNER_CHECK(!paths.Select(manager));
        request.From = data.Earlier.Nodes;
        RUNNER_CHECK(paths.Select(manager) == earlier);
        // The queue head can change between endpoint searches, even within one unit.
        data.Replacement = request;
        manager.Request = GPointer<NavigationRequest>::Of(&data.Replacement);
        RUNNER_CHECK(!paths.Select(manager));
        manager.Request = GPointer<NavigationRequest>::Of(&request);
        request.From = data.Earlier.Nodes + data.Earlier.Count;
        RUNNER_CHECK(!paths.Select(manager));
        request.State = NavigationRequest::StartSearch;
        data.Nodes[0].Index = UINT32_MAX;
        RUNNER_CHECK(!paths.Select(manager));
        data.Nodes[0].Index = 0;
        request.Goal[0] = 24.f;
        RUNNER_CHECK(!paths.Select(manager));
        request.Goal[0] = 12.f;
        RUNNER_CHECK(paths.Select(manager) == earlier);
        paths.Stop();
        RUNNER_CHECK(!paths.Select(manager));
    }

    const Suite Actors(BRUNNER_TEST_NAME, "actor-lifetime", ActorLifetime); ///< Release the departing unit’s actors.
    const Suite Paths(BRUNNER_TEST_NAME, "navigation", Navigation);         ///< Endpoint ownership, active-bank priority and teardown.
    const Suite Ambient(BRUNNER_TEST_NAME, "ambience", Ambience);           ///< Tickets and path state across handovers.
    const Suite Storage(BRUNNER_TEST_NAME, "arenas", Arenas);               ///< Checked ranges and paired ownership.
    const Suite ScriptsByAddress(BRUNNER_TEST_NAME, "scripts", Scripts);    ///< Exact registrations and mixed list order.
    const Suite Effects(BRUNNER_TEST_NAME, "placements", Placements);       ///< Transfer boundaries and ownership of persistent effects.
    const Suite Grass(BRUNNER_TEST_NAME, "scenery", Scenery);               ///< Live geometry without script or draw-list reuse.
    const Suite Transition(BRUNNER_TEST_NAME, "handover", Handover);        ///< Both slot orders through all representable units.
}
