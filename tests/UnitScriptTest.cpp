#include <foundry/black/Streaming.hpp>
#include <foundry/events/EventBus.hpp>
#include <foundry/script/UnitEvents.hpp>

#include <bjit/guest/Machine.hpp>
#include <runner/tests/Suite.hpp>

#include <algorithm>
#include <bit>
#include <limits>

/// Synthetic stages built in the same guest address space as the game.
namespace
{
    using namespace black;
    using namespace foundry::script;
    using runner::tests::Suite;

    constexpr ScriptKey Door = { 1, 2 };   ///< Area present in the unmodified script.
    constexpr ScriptKey Wait = { 2, 2 };   ///< Area's original timer.
    constexpr ScriptKey First = { 3, 2 };  ///< First subscriber's soldier.
    constexpr ScriptKey Hold = { 4, 2 };   ///< First subscriber's order.
    constexpr ScriptKey Second = { 5, 2 }; ///< Second subscriber's soldier.
    constexpr ScriptKey Delay = { 6, 2 };  ///< Second subscriber's timer.

    /// A relocated timer and area in game memory, each payload aligned for the game's vector loads.
    struct alignas(16) File
    {
        std::array<ScriptRecord, 2> Records; ///< Two native objects.
        AreaRecord Area;                     ///< Volume triggering the timer.
        TimerRecord Timer;                   ///< Unmodified timer payload.
        ScriptKey Link;                      ///< Authored edge, kept across contributions.
    };

    /// @param header Empty header to populate.
    /// @param file Guest memory for the original two objects.
    void Initialize(StageScript& header, File& file)
    {
        file = {};
        file.Link = Wait;
        file.Area.Armed = 1;
        file.Area.Links = GPointer<ScriptKey>::Of(&file.Link).GetAddress();
        file.Area.LinkCount = 1;
        file.Timer.Delay = 3.25f;
        file.Records[0] = { AreaRecord::Kind, std::bit_cast<std::int32_t>(GPointer<AreaRecord>::Of(&file.Area).GetAddress()), Door };
        file.Records[1] = { TimerRecord::Kind, std::bit_cast<std::int32_t>(GPointer<TimerRecord>::Of(&file.Timer).GetAddress()), Wait };
        header.Count = file.Records.size();
        header.Records = GPointer<ScriptRecord>::Of(file.Records.data()).GetAddress();
        header.Counts[StageScript::TimerList] = 1;
    }

    /// @param run Check to perform with the editor, header and original file.
    /// @tparam Check Unit assertion group.
    template <typename Check>
    void WithUnit(Check run)
    {
        bjit::guest::Machine machine;
        foundry::GAllocation original;
        RUNNER_CHECK(original.Reserve(machine, sizeof(File)));
        if (!original)
            return;
        const GPointer<File> file(original.GetAddress());
        StageScript header = {};
        Initialize(header, *file);
        {
            UnitScript script(machine, header);
            run(script, header, *file);
        }
        std::array<std::byte, 1> probe = {};
        RUNNER_CHECK(machine.ReadMemory(original.GetAddress(), probe));
        if (header.Records != original.GetAddress())
            RUNNER_CHECK(!machine.ReadMemory(header.Records, probe));
    }

    /// Two mods extend the same trigger and a third contribution conflicts. The original and both successes persist.
    void Compose()
    {
        WithUnit([](UnitScript& script, StageScript& header, const File& original)
        {
            foundry::events::EventBus bus;
            UnitSlot slot = {};
            Preparing event({ 2, 1, 3, 17 }, slot, script);
            int order = 0;
            const auto later = bus.Subscribe<Preparing>([&](Preparing& stage)
            {
                RUNNER_CHECK(++order == 2);
                RUNNER_CHECK(stage.Location.Number == 3 && stage.Location.Load == 17);
                const auto* first = stage.Script.GetSpawn(First);
                RUNNER_CHECK(first && first->Order == Hold);
                if (!first)
                    return;
                const std::array spawns = { Addition<SpawnRecord>{ Second, *first } };
                const std::array timers = { Addition<TimerRecord>{ Delay, { 0, 0, 1.25f, {} } } };
                const std::array links = { Link{ Door, Delay }, Link{ Delay, Second } };
                const auto result = stage.Script.Apply({ .Spawns = spawns, .Timers = timers, .Links = links });
                RUNNER_CHECK(result.has_value());
                RUNNER_CHECK(stage.Script.GetSpawn(First) == first);
            }, 10);
            const auto early = bus.Subscribe<Preparing>([&](Preparing& stage)
            {
                RUNNER_CHECK(++order == 1);
                Addition<HoldRecord> point{ Hold, {} };
                point.Data.Radius = 3.f;
                point.Data.Animations = HoldRecord::NoAnimations;
                Addition<SpawnRecord> soldier{ First, {} };
                soldier.Data.Class = 6;
                soldier.Data.Order = Hold;
                const std::array links = { Link{ Door, First }, Link{ Wait, First } };
                const auto result = stage.Script.Apply({ .Holds = { &point, 1 }, .Spawns = { &soldier, 1 }, .Links = links });
                RUNNER_CHECK(result.has_value());
            });
            const auto conflict = bus.Subscribe<Preparing>([&](Preparing& stage)
            {
                RUNNER_CHECK(++order == 3);
                const auto table = header.Records;
                const std::array timers = { Addition<TimerRecord>{ Door, {} } };
                const auto result = stage.Script.Apply({ .Timers = timers });
                RUNNER_CHECK(!result && header.Records == table);
            }, 20);
            bus.Publish(event);
            RUNNER_CHECK(order == 3 && header.Count == 6 && header.Spawns == 2);
            RUNNER_CHECK(header.OtherCounts[StageScript::OrderList] == 1 && header.Counts[StageScript::TimerList] == 2);
            RUNNER_CHECK(std::ranges::equal(script.GetLinks(Door), std::array{ Wait, First, Delay }));
            RUNNER_CHECK(std::ranges::equal(script.GetLinks(Wait), std::array<ScriptKey, 1>{ First }));
            RUNNER_CHECK(std::ranges::equal(script.GetLinks(Delay), std::array<ScriptKey, 1>{ Second }));
            RUNNER_CHECK(script.GetTimer(Wait) && script.GetTimer(Wait)->Delay == 3.25f);
            RUNNER_CHECK(script.GetHold(Hold) && script.GetHold(Hold)->Radius == 3.f && script.GetArea(Door)->Armed);
            RUNNER_CHECK(script.GetSpawn(Second) && script.Find(Second)->Kind == SpawnRecord::LastEnemy);
            RUNNER_CHECK(!script.GetSpawn(Wait) && !script.GetArea(First) && !script.GetTimer(Hold));
            for (const auto& record : script.GetRecords())
                RUNNER_CHECK(record.Payload % 16 == 0);
            RUNNER_CHECK(original.Area.LinkCount == 1 && original.Link == Wait && !original.Timer.LinkCount);
        });
    }

    /// Invalid batches must not leave hidden changes to the table or list sizes.
    void Reject()
    {
        WithUnit([](UnitScript& script, StageScript& header, File& original)
        {
            const auto address = header.Records;
            RUNNER_CHECK(script.Apply({}).has_value());
            const std::array duplicate = { Addition<SpawnRecord>{ First, {} }, Addition<SpawnRecord>{ First, {} } };
            RUNNER_CHECK(!script.Apply({ .Spawns = duplicate }));
            const std::array link = { Link{ Door, First }, Link{ Door, Wait } };
            auto bad = duplicate[0];
            const Changes changes{ .Spawns = { &bad, 1 } };
            RUNNER_CHECK(!script.Apply({ .Spawns = changes.Spawns, .Links = link }));
            bad.Data.Order = Wait;
            RUNNER_CHECK(!script.Apply(changes));
            bad.Data.Order = {};
            bad.Data.Class = 7;
            RUNNER_CHECK(!script.Apply(changes));
            bad.Data.Class = 0;
            bad.Data.Targets = address;
            bad.Data.TargetCount = 1;
            RUNNER_CHECK(!script.Apply(changes));
            bad.Data = {};
            bad.Data.Delay = std::numeric_limits<float>::quiet_NaN();
            RUNNER_CHECK(!script.Apply(changes));
            bad.Data = {};
            header.Spawns = UINT16_MAX;
            RUNNER_CHECK(!script.Apply(changes));
            header.Spawns = 0;
            const std::array edge = { Link{ Door, First } };
            original.Area.LinkCount = UINT8_MAX;
            RUNNER_CHECK(!script.Apply({ .Spawns = changes.Spawns, .Links = edge }));
            original.Area.LinkCount = 1;
            original.Area.Links = UINT32_MAX - 3;
            RUNNER_CHECK(!script.Apply({ .Spawns = changes.Spawns, .Links = edge }));
            original.Records[0].Payload = 0;
            RUNNER_CHECK(!script.GetArea(Door));
            RUNNER_CHECK(!script.Apply({ .Spawns = changes.Spawns, .Links = edge }));
            RUNNER_CHECK(header.Count == 2 && header.Records == address && !header.Spawns && !script.Find(First));
            header.Records = UINT32_MAX - 3;
            RUNNER_CHECK(!script.Apply(changes));
            header.Records = address;
        });
    }

    /// The last serializable output must fit and the next addition must fail atomically.
    void Boundary()
    {
        WithUnit([](UnitScript& script, StageScript& header, const File&)
        {
            std::array<Addition<SpawnRecord>, 254> spawns = {};
            std::array<Link, 254> links = {};
            for (std::uint32_t i = 0; i < links.size(); ++i)
            {
                spawns[i].Key = { i + 1, 9 };
                links[i] = { Door, spawns[i].Key };
            }
            RUNNER_CHECK(script.Apply({ .Spawns = spawns, .Links = links }).has_value());
            const std::array extra = { Addition<SpawnRecord>{ First, {} } };
            const std::array edge = { Link{ Door, First } };
            RUNNER_CHECK(!script.Apply({ .Spawns = extra, .Links = edge }));
            RUNNER_CHECK(script.GetLinks(Door).size() == 255 && header.Spawns == 254 && !script.Find(First));
        });
    }

    /// A contributor can discard stale rules without rebuilding on every retry.
    void CacheRules()
    {
        foundry::events::EventBus bus;
        bool changed = false;
        bool observed = false;
        const auto rules = bus.Subscribe<Reusing>([&](Reusing& event)
        {
            if (changed && event.Location.Load == 17)
                event.Reload();
        }, 0);
        const auto reader = bus.Subscribe<Reusing>([&](const Reusing& event)
        {
            observed = event.NeedsReload();
        }, 1);
        Reusing same({ 1, 1, 3, 17 });
        bus.Publish(same);
        RUNNER_CHECK(!observed && !same.NeedsReload());
        changed = true;
        Reusing stale(same.Location);
        bus.Publish(stale);
        RUNNER_CHECK(observed && stale.NeedsReload());
        Reusing fresh({ 1, 1, 3, 18 });
        bus.Publish(fresh);
        RUNNER_CHECK(!observed && !fresh.NeedsReload());
    }

    const Suite Retry(BRUNNER_TEST_NAME, "cached-rules", CacheRules);               ///< Rule invalidation across attempts.
    const Suite Contributions(BRUNNER_TEST_NAME, "multiple-contributors", Compose); ///< Shared event and ordered edits.
    const Suite Atomicity(BRUNNER_TEST_NAME, "atomic-rejection", Reject);           ///< Malformed payloads and mismatches.
    const Suite Capacity(BRUNNER_TEST_NAME, "trigger-capacity", Boundary);          ///< Width of the resolved trigger count.
}
