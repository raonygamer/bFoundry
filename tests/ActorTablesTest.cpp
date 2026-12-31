#include <foundry/fixes/detail/ActorTables.hpp>
#include <foundry/fixes/detail/ActorTargets.hpp>

#include <bjit/guest/Machine.hpp>
#include <runner/tests/Suite.hpp>

#include <array>
#include <memory>

/// Exercise relocation against the real guest pointer representation.
namespace
{
    using namespace black;
    using foundry::GAllocation;
    using foundry::fixes::ActorTables;
    using runner::tests::Suite;

    /// The title uses 32 bodies, 16 behaviours and 44 animation workspaces.
    struct Original
    {
        CharacterPool Pool;                         ///< Available and active lists.
        AIManager Manager;                          ///< Inline brains and behaviour indices.
        AnimationStorage Animations;                ///< Separate current and transition workspaces.
        std::array<GPointer<Character>, 32> Free;   ///< Original free list.
        std::array<GPointer<Character>, 16> Living; ///< Original living list.
        std::array<GPointer<void>, 16> Objects;     ///< Native behaviour pointers.
        std::array<std::uint8_t, 16> Used;          ///< Ownership flags.
        std::array<GPointer<std::byte>, 44> Blocks; ///< Initial workspace addresses.
        std::array<GPointer<std::byte>, 44> Active; ///< Workspace leases.
        std::array<std::byte, 4096> Work;           ///< Stand-ins for original plus extra blocks.

        /// Leave holes in the same places in each sparse list.
        void Bind()
        {
            const auto body = GPointer<Soldier>::Of(&Pool.Soldiers[7]).As<Character>();
            Living[13] = body;
            Free[31] = GPointer<Soldier>::Of(&Pool.Soldiers[25]).As<Character>();
            Objects[14] = body.As<void>();
            Used[14] = 1;
            Blocks[43] = Active[43] = GPointer<std::byte>::Of(&Work[43]);
            Pool.Capacity = 16;
            Pool.Count = 1;
            Pool.Available = { 0, 32, 1, GPointer<GPointer<Character>>::Of(Free.data()) };
            Pool.Living = GPointer<GPointer<Character>>::Of(Living.data());
            Manager.Count = 16;
            Manager.Behaviours = GPointer<GPointer<void>>::Of(Objects.data());
            Manager.Used = GPointer<std::uint8_t>::Of(Used.data());
            Animations.Capacity = 44;
            Animations.Stride = 8;
            Animations.Blocks = GPointer<GPointer<std::byte>>::Of(Blocks.data());
            Animations.Active = GPointer<GPointer<std::byte>>::Of(Active.data());
        }
    };

    /// Preserve sparse references and workspace numbers across geometric index growth.
    void Expand()
    {
        bjit::guest::Machine machine;
        GAllocation memory;
        RUNNER_CHECK(memory.Reserve(machine, sizeof(Original)));
        if (!memory)
            return;
        auto& data = *std::construct_at(GPointer<Original>(memory.GetAddress()).Get());
        data.Bind();
        auto& pool = data.Pool;
        auto& ai = data.Manager;
        auto& rig = data.Animations;
        ActorTables tables;
        for (std::uint32_t page = 0; page < 12; ++page)
        {
            const auto oldList = pool.Living;
            const auto first = pool.Capacity;
            const auto slot = rig.Capacity;
            GAllocation old;
            RUNNER_CHECK(tables.Reserve(machine, pool, ai, rig, 16));
            RUNNER_CHECK(first == pool.Capacity && oldList == pool.Living);
            const auto work = GPointer<std::byte>::Of(&data.Work[64 + 256 * page]);
            tables.Publish(pool, ai, rig, work, old);
            RUNNER_CHECK(pool.Capacity == first + 16 && pool.Count == page + 1 && pool.Active().size() == pool.Capacity);
            RUNNER_CHECK(pool.Available.Capacity == pool.Capacity + 16 && pool.Available.Count == 1);
            RUNNER_CHECK(pool.Available.Slots[31] == data.Free[31] && pool.Living[13] == data.Living[13]);
            RUNNER_CHECK(oldList[13] == data.Living[13] && !pool.Living[first] && !pool.Living[first + 15]);
            RUNNER_CHECK(ai.Count == pool.Capacity && ai.Used[14] && ai.Behaviours[14] == data.Objects[14]);
            RUNNER_CHECK(!ai.Behaviours[first] && !ai.Used[first] && rig.Active[43] == data.Active[43]);
            RUNNER_CHECK(rig.Capacity == slot + 32 && rig.Blocks[slot] == work && rig.Blocks[slot + 31] == work + 248 && !rig.Active[slot]);
            tables.GetRanks()[pool.Available.Capacity - 1] = { data.Living[13], 1 };
            RUNNER_CHECK(!ai.Used[0] && ai.Used[14]);
            if (page)
                RUNNER_CHECK(ai.Used[first - 1] && rig.Active[slot - 1] && pool.Living[first - 1] == data.Living[13]);
            pool.Living[first + 15] = data.Living[13];
            ++pool.Count;
            ai.Used[first + 15] = 1;
            rig.Active[slot + 31] = rig.Blocks[slot + 31];
        }
        const auto list = pool.Living;
        RUNNER_CHECK(!tables.Reserve(machine, pool, ai, rig, UINT32_MAX));
        RUNNER_CHECK(!tables.Reserve(machine, pool, ai, rig, 0));
        --ai.Count;
        RUNNER_CHECK(!tables.Reserve(machine, pool, ai, rig, 16));
        RUNNER_CHECK(pool.Living == list && pool.Capacity == 208);
    }

    /// Native loads use a twelve-byte stride. Exercise all three four-byte alignments,
    /// both address orders, a full table and reuse after the title marks a slot free.
    void Targets()
    {
        using foundry::fixes::ActorPage;
        using foundry::fixes::ActorTargets;
        bjit::guest::Machine machine;
        GAllocation memory;
        constexpr auto Stride = (sizeof(ActorPage) + 31u) & ~std::size_t{ 15 };
        RUNNER_CHECK(memory.Reserve(machine, 6 * Stride + sizeof(AIManager)));
        if (!memory)
            return;
        const GPointer<std::byte> base(memory.GetAddress());
        auto& manager = *std::construct_at((base + 3 * Stride).As<AIManager>().Get());
        manager.Occupied = UINT32_MAX;
        const auto origin = GPointer<AITarget>::Of(manager.Targets.data());
        const auto aligned = (sizeof(AIManager) + 15u) & ~std::size_t{ 15 };
        for (std::size_t n = 0; n < 6; ++n)
        {
            auto location = base + n * Stride + (n < 3 ? 0 : aligned);
            auto& page = *std::construct_at(location.As<ActorPage>().Get());
            const auto start = GPointer<std::byte>::Of(page.TargetSpace.data()).GetAddress();
            const auto body = GPointer<Soldier>::Of(&page.Bodies[0]).As<Character>();
            ActorTargets::Reset(manager, page);
            RUNNER_CHECK(ActorTargets::Claim(manager, page, nullptr) == -1);
            auto first = ActorTargets::Claim(manager, page, body);
            RUNNER_CHECK(first >= 32);
            if (first < 32)
                return;
            RUNNER_CHECK((origin + first).GetAddress() >= start);
            RUNNER_CHECK((origin + first + ActorPage::Size).GetAddress() <= start + page.TargetSpace.size());
            for (std::uint32_t index = 1; index < ActorPage::Size; ++index)
            {
                const auto current = GPointer<Soldier>::Of(&page.Bodies[index]).As<Character>();
                const auto id = ActorTargets::Claim(manager, page, current);
                RUNNER_CHECK(id == first + static_cast<std::int32_t>(index));
                RUNNER_CHECK(id >= 0 && (origin + id)->ID == id && (origin + id)->Body == current && (origin + id)->Kind == 0);
            }
            RUNNER_CHECK(ActorTargets::Claim(manager, page, body) == -1);
            (origin + first + 5)->Kind = AITarget::Vacant;
            RUNNER_CHECK(ActorTargets::Claim(manager, page, body) == first + 5);
            ActorTargets::Reset(manager, page);
            RUNNER_CHECK(!(origin + first)->Body && (origin + first)->Kind == AITarget::Vacant);
            RUNNER_CHECK(manager.Occupied == UINT32_MAX && !manager.Targets[0].Body && !manager.Targets[31].Body);
        }
    }

    const Suite Identities(BRUNNER_TEST_NAME, "target-identity", Targets); ///< No aliasing of occupied records.
    const Suite Growth(BRUNNER_TEST_NAME, "sparse-growth", Expand);        ///< All tables grow in step.
}
