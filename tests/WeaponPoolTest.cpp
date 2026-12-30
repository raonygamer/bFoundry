#include <foundry/fixes/WeaponPool.hpp>
#include <foundry/fixes/detail/WeaponPages.hpp>

#include <bjit/guest/Machine.hpp>
#include <runner/tests/Suite.hpp>

#include <limits>
#include <memory>

namespace
{
    using foundry::GAllocation;
    using foundry::GPointer;
    using foundry::fixes::WeaponPages;
    using foundry::fixes::WeaponPool;
    using runner::tests::Suite;
    using Database = black::WeaponDatabase;
    using Gun = black::WeaponInstance;
    using Mode = black::FireMode;

    /// Original arrays and a pair of definitions, one single-mode and one with a secondary.
    struct Catalog
    {
        Database Root;                                             ///< First allocator.
        black::WeaponTable Table;                                  ///< Two supported weapons.
        std::array<black::WeaponDefinition, 2> Definitions;        ///< Shared by every page.
        std::array<black::WeaponOptics, 2> Optics;                 ///< Secondary on the second entry.
        alignas(16) std::array<Gun, Database::InstanceCount> Guns; ///< Original instances.
        std::array<std::uint8_t, Database::InstanceCount> Used;    ///< Occupancy bytes.
        std::array<Mode, Database::ModeCount> Modes;               ///< Original modes.
        std::array<std::uint8_t, Database::ModeCount> Active;      ///< Mode claims.

        /// Links the native views after the object has its guest address.
        void Bind()
        {
            Root.Table = GPointer<black::WeaponTable>::Of(&Table);
            Table.Count = 2;
            Table.Definitions = GPointer<black::WeaponDefinition>::Of(Definitions.data());
            for (std::size_t i = 0; i < 2; ++i)
                Definitions[i].Optics = GPointer<black::WeaponOptics>::Of(&Optics[i]);
            Optics[1].Secondary = Definitions[0].Optics;
            Root.Instances = GPointer<Gun>::Of(Guns.data());
            Root.Occupied = GPointer<std::uint8_t>::Of(Used.data());
            Root.Modes = GPointer<Mode>::Of(Modes.data());
            Root.ModeOccupied = GPointer<std::uint8_t>::Of(Active.data());
        }
    };

    /// @param test Runs while the catalog and its machine are both live.
    /// @tparam Test Callable receiving the machine, catalog and page registry.
    template <typename Test>
    void WithCatalog(Test test)
    {
        bjit::guest::Machine machine;
        GAllocation mapping;
        RUNNER_CHECK(mapping.Reserve(machine, sizeof(Catalog)));
        if (!mapping)
            return;
        auto& catalog = *std::construct_at(GPointer<Catalog>(mapping.GetAddress()).Get());
        catalog.Bind();
        WeaponPages pages;
        pages.Reset(catalog.Root);
        test(machine, catalog, pages);
    }

    /// The native arrays can exhaust at different times. A mode pair must stay together.
    void Pair()
    {
        WithCatalog([](auto& machine, Catalog& catalog, WeaponPages& pages)
        {
            auto& db = catalog.Root;
            RUNNER_CHECK(!pages.Prepare(machine, 2));
            RUNNER_CHECK(pages.Prepare(machine, 0) == &db);
            catalog.Active.fill(1);
            catalog.Active[47] = 0;
            RUNNER_CHECK(WeaponPool::Prepare(db, 0) && !WeaponPool::Prepare(db, 1));
            RUNNER_CHECK(pages.Prepare(machine, 0) == &db && !pages.GetSize());
            auto* pair = pages.Prepare(machine, 1);
            RUNNER_CHECK(pair && pair != &db && pages.GetSize() == 1);
            if (!pair)
                return;
            RUNNER_CHECK(pages.Modes(machine, catalog.Guns[0], true) == pair);
            RUNNER_CHECK(pages.Modes(machine, catalog.Guns[0], false) == &db);
            RUNNER_CHECK(pages.Extra(pair->Modes.GetAddress()) == pair);
            RUNNER_CHECK(pages.Extra(db.Modes.GetAddress()) == nullptr);
            std::fill_n(pair->ModeOccupied.Get(), Database::ModeCount, 1);
            auto* next = pages.Modes(machine, pair->Instances[0], true);
            RUNNER_CHECK(next && next != pair && next != &db && pages.GetSize() == 2);
            pair->ModeOccupied[17] = pair->ModeOccupied[49] = 0;
            RUNNER_CHECK(pages.Modes(machine, pair->Instances[0], true) == pair);
            RUNNER_CHECK(pages.Prepare(machine, 1) == pair);
        });
    }

    /// More than 128 simultaneous instances must never enter an eight-bit native scan together.
    void Overflow()
    {
        WithCatalog([](auto& machine, Catalog& catalog, WeaponPages& pages)
        {
            auto& root = catalog.Root;
            catalog.Used.fill(1);
            RUNNER_CHECK(!WeaponPool::Prepare(root, 0));
            RUNNER_CHECK(WeaponPool::GetCapacity(root) == Database::InstanceCount);
            RUNNER_CHECK(WeaponPool::Find(root, Database::InstanceCount - 1) == &catalog.Guns.back());
            RUNNER_CHECK(!WeaponPool::Find(root, std::numeric_limits<std::size_t>::max()));
            RUNNER_CHECK(WeaponPool::Index(root, catalog.Guns.back()) == Database::InstanceCount - 1);
            constexpr auto Width = Database::InstanceCount;
            constexpr std::size_t Count = 8;
            std::array<Database*, Count> owners = {};
            for (std::size_t i = 0; i < Count * Width; ++i)
            {
                auto* page = pages.Prepare(machine, 0);
                RUNNER_CHECK(page && page != &root);
                if (!page)
                    return;
                const auto local = i % Width;
                if (!local)
                    owners[i / Width] = page;
                auto& weapon = page->Instances[local];
                RUNNER_CHECK(page == owners[i / Width] && page->Table == root.Table);
                RUNNER_CHECK(!page->Occupied[local] && !pages.Index(root, weapon));
                RUNNER_CHECK(GPointer<Gun>::Of(&weapon).GetAddress() % 16 == 0);
                page->Occupied[local] = 1;
                RUNNER_CHECK(pages.Index(root, weapon) == Width + i);
            }
            RUNNER_CHECK(pages.GetSize() == Count);
            auto* first = owners.front();
            first->Occupied[31] = 0;
            pages.Revisit((first->Instances + 31).GetAddress());
            RUNNER_CHECK(pages.Prepare(machine, 0) == first && pages.GetSize() == Count);
            RUNNER_CHECK(!pages.Index(root, first->Instances[31]));
            const auto address = owners.back()->Modes.GetAddress();
            pages.Reset(root);
            std::array<std::byte, 1> probe = {};
            RUNNER_CHECK(!pages.GetSize() && !pages.Extra(address) && !machine.ReadMemory(address, probe));
            RUNNER_CHECK(machine.ReadMemory(root.Modes.GetAddress(), probe));
        });
    }

    const Suite ModePairs(BRUNNER_TEST_NAME, "mode-pairs", Pair);       ///< Single to dual replacement.
    const Suite Stable(BRUNNER_TEST_NAME, "carried-weapons", Overflow); ///< Page-local release and reset.
}
