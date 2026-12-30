#include <foundry/fixes/detail/ActorTables.hpp>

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

    const Suite Growth(BRUNNER_TEST_NAME, "sparse-growth", Expand); ///< All tables grow in step.
}
