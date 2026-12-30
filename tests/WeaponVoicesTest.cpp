#include <foundry/fixes/detail/WeaponVoices.hpp>

#include <bjit/guest/Machine.hpp>
#include <runner/tests/Suite.hpp>

#include <algorithm>
#include <array>
#include <memory>

namespace
{
    using black::WeaponSound;
    using foundry::GPointer;

    /// Original constructor output and an independent ordering of the same records.
    struct Native
    {
        std::array<WeaponSound, 32> Voices;          ///< The initial slots at USA 0x14D494.
        std::array<GPointer<WeaponSound>, 32> Order; ///< Pointers sorted by mixer priority.
    };

    /// Cross several page boundaries with a nontrivial priority order and reuse the mapping.
    void Grow()
    {
        bjit::guest::Machine machine;
        foundry::GAllocation memory;
        RUNNER_CHECK(memory.Reserve(machine, sizeof(Native)));
        if (!memory)
            return;
        auto& source = *std::construct_at(GPointer<Native>(memory.GetAddress()).Get());
        for (auto& voice : source.Voices)
            voice.State = 7;
        const black::WeaponVoices original{ GPointer<WeaponSound>::Of(source.Voices.data()), GPointer<GPointer<WeaponSound>>::Of(source.Order.data()), 32 };
        foundry::fixes::WeaponVoices pool;
        auto table = original;
        RUNNER_CHECK(!pool.Append(table));
        RUNNER_CHECK(pool.Initialize(machine, table));
        if (table.Records == original.Records)
            return;
        const auto first = table.Records;
        std::reverse(table.Order.Get(), table.Order.Get() + table.Count);
        first->Claimed = 1;
        first->State = WeaponSound::Looping;
        first->Pitch = .8f;
        for (unsigned n = 32; n < 2050; ++n)
        {
            const auto extra = pool.Append(table);
            RUNNER_CHECK(extra && table.Count == n + 1 && extra == first + n);
            if (!extra)
                return;
            RUNNER_CHECK(extra->Claimed && extra->State == 7 && extra->Pitch == first->Pitch);
            RUNNER_CHECK(table.Order[n] == extra && table.Order[0] == first + 31 && table.Order[31] == first);
        }
        RUNNER_CHECK(first->State == WeaponSound::Looping && table.Records == first);
        auto changed = table;
        changed.Order = original.Order;
        RUNNER_CHECK(!pool.Append(changed) && changed.Count == table.Count);
        table = original;
        RUNNER_CHECK(pool.Initialize(machine, table));
        RUNNER_CHECK(table.Count == 32 && table.Records == first && !first->Claimed && first->State == 7);
        RUNNER_CHECK(pool.Append(table) == first + 32 && first[32].Pitch == 0);
    }

    const runner::tests::Suite Growth(BRUNNER_TEST_NAME, "voice-growth", Grow); ///< Stable slots across growth and restart.
}
