#include <foundry/GAllocation.hpp>
#include <foundry/assets/detail/ArchiveRelease.hpp>
#include <foundry/assets/detail/PropPlan.hpp>
#include <foundry/black/PickupModel.hpp>
#include <foundry/debug/PropDirector.hpp>
#include <foundry/fixes/detail/PoolProgress.hpp>

#include <bjit/guest/Machine.hpp>
#include <runner/tests/Suite.hpp>

#include <array>
#include <cstring>
#include <limits>
#include <type_traits>
#include <utility>

namespace
{
    using namespace black;
    using foundry::assets::PropPlan;
    using runner::tests::Suite;

    /// The inline accessors of existing mods depend on the next MissionTools
    /// member remaining at the same offset with either supported standard library.
    struct PreviousDirector
    {
        std::vector<std::unique_ptr<UnitProp>> Objects; ///< Added prop owners.
        std::map<std::uint64_t, UnitProp*> Added;       ///< Live keys.
        std::map<std::uint64_t, PropPlacement> Changes; ///< Local edits.
        bool Installed;                                 ///< Availability.
    };

    static_assert(sizeof(foundry::debug::PropDirector) == sizeof(PreviousDirector));
    static_assert(alignof(foundry::debug::PropDirector) == alignof(PreviousDirector));

    /// Failed acquisition never grants placement or requires a live runtime to release.
    void Tickets()
    {
        using foundry::assets::Props;
        static_assert(std::is_nothrow_move_constructible_v<Props::Ticket>);
        static_assert(std::is_nothrow_move_assignable_v<Props::Ticket>);
        static_assert(!std::is_copy_constructible_v<Props::Ticket>);
        static_assert(!std::is_copy_assignable_v<Props::Ticket>);
        Props::Ticket owner;
        RUNNER_CHECK(!owner);
        {
            Props service;
            constexpr std::array<std::uint32_t, 1> Selection = { 0 };
            RUNNER_CHECK(!service.Acquire({}, {}));
            auto ticket = service.Acquire({ 3, 1, 1 }, Selection);
            RUNNER_CHECK(!ticket);
            owner = std::move(ticket);
            RUNNER_CHECK(!ticket && !owner);
        }
        owner.Release();
        owner.Release();
        RUNNER_CHECK(!owner);
    }

    /// Both the presentation window and individual resource use cross 32-bit wrap.
    void Retirement()
    {
        using foundry::assets::ArchiveRelease;
        using foundry::fixes::PoolProgress;
        using foundry::host::d3d::layout::Surface;
        using foundry::host::d3d::layout::Texture;
        constexpr auto Last = std::numeric_limits<std::uint32_t>::max();
        constexpr auto Image = Texture::TypeTexture | 1u;
        RUNNER_CHECK(!PoolProgress::HasPassed(4, 6));
        RUNNER_CHECK(PoolProgress::HasPassed(4, 7));
        RUNNER_CHECK(!PoolProgress::HasPassed(Last - 1, 0));
        RUNNER_CHECK(PoolProgress::HasPassed(Last - 1, 1));
        RUNNER_CHECK(ArchiveRelease::IsIdle(Image, 0, Last));
        RUNNER_CHECK(ArchiveRelease::IsIdle(Image, 7, 7));
        RUNNER_CHECK(!ArchiveRelease::IsIdle(Image + 1, 7, 9));
        RUNNER_CHECK(!ArchiveRelease::IsIdle(Image | Surface::DeviceReference, 7, 9));
        RUNNER_CHECK(!ArchiveRelease::IsIdle(1, 7, 6));
        RUNNER_CHECK(!ArchiveRelease::IsIdle(1, 1, Last));
        RUNNER_CHECK(ArchiveRelease::IsIdle(1, Last, 1));
    }

    /// Reject incomplete arrays and unsorted section boundaries before model lookup.
    void Placements()
    {
        std::array<std::byte, 0x181> file = {};
        UnitFile unit = {};
        unit.Textures = 0xA0;
        unit.Models = 0xB0;
        unit.Animations = 0xC0;
        unit.Props = 0xE1;
        unit.PropCount = 2;
        PropPlacement placement = {};
        placement.Keys = { 0xDEADBEEF, 0x23, 1, 2 };
        std::memcpy(file.data(), &unit, sizeof(unit));
        std::memcpy(file.data() + unit.Props, &placement, sizeof(placement));
        placement.Keys = { 7, 0, 1, 3 };
        std::memcpy(file.data() + unit.Props + sizeof(placement), &placement, sizeof(placement));
        PropPlan plan;
        RUNNER_CHECK(plan.Read(file));
        RUNNER_CHECK(plan.Models.size() == 2 && plan.Models[0] == 0x23DEADBEEFull && plan.Models[1] == 7);
        RUNNER_CHECK(!plan.Read(std::span(file).first(file.size() - 1)));
        unit.Props = std::numeric_limits<std::uint32_t>::max();
        std::memcpy(file.data(), &unit, sizeof(unit));
        RUNNER_CHECK(!plan.Read(file));
        unit.Props = 0xE1;
        unit.Animations = unit.Models + 4;
        std::memcpy(file.data(), &unit, sizeof(unit));
        RUNNER_CHECK(!plan.Read(file));
        RUNNER_CHECK(plan.Header.Animations == 0xC0 && plan.Models.size() == 2);

        foundry::debug::PropDirector director;
        const std::array<std::uint32_t, 1> selection = { 0 };
        RUNNER_CHECK(!director.GetProps().Prepare({ 3, 1, 1 }, selection));
        RUNNER_CHECK(!director.GetProps().Prepare({}, {}));
        UnitProp detached = {};
        RUNNER_CHECK(!foundry::assets::Props::Show(detached));
        detached.Active = 1;
        RUNNER_CHECK(!foundry::assets::Props::Show(detached));
        foundry::assets::Props::Hide(detached);
        RUNNER_CHECK(detached.Active);
    }

    /// @return A synthetic compound with two geometric components, one further
    ///         damage state and three independent collision leaves.
    auto Model()
    {
        std::array<std::byte, 0x500> data = {};
        PickupModel mesh = {};
        mesh.Materials = GPointer<const PickupMaterial>(0x70);
        mesh.MaterialBytes = 33;
        mesh.Parameters = GPointer<const std::byte>(0xA0);
        mesh.ParameterBytes = 32;
        mesh.LinkCount = 1;
        mesh.Links = decltype(mesh.Links)(0xC0);
        constexpr std::uint32_t Link = 0xD0;
        std::memcpy(data.data() + mesh.Links.GetAddress(), &Link, sizeof(Link));
        std::memcpy(data.data(), &mesh, sizeof(mesh));
        PropModel prop;
        std::memcpy(&prop, data.data(), sizeof(prop));
        prop.Parts = GPointer<PropPart>(0x100);
        prop.Parents = GPointer<std::int32_t>(0x400);
        prop.StateCount = 3;
        prop.ComponentCount = 2;
        prop.ShapeCount = 2;
        std::memcpy(data.data(), &prop, sizeof(prop));
        std::array<PropPart, 3> parts = {};
        parts[0].States = 2;
        parts[0].Next = 2;
        parts[1].Next = parts[2].Next = -1;
        std::memcpy(data.data() + prop.Parts.GetAddress(), parts.data(), sizeof(parts));
        constexpr std::array<std::int32_t, 2> Parents = { -1, 0 };
        std::memcpy(data.data() + prop.Parents.GetAddress(), Parents.data(), sizeof(Parents));
        constexpr std::array<std::uint32_t, 2> Frames = { 0x410, 0x450 };
        std::memcpy(data.data() + offsetof(PickupModel, Unknown54), Frames.data(), sizeof(Frames));
        std::memset(data.data() + Frames[1], 0xFF, sizeof(std::int32_t));
        return data;
    }

    /// Validate every component and damage state before the title may read them.
    void Models()
    {
        auto data = Model();
        RUNNER_CHECK(PropPlan::Supports(data));
        RUNNER_CHECK(!PropPlan::Supports(std::span(data).first(0x407)));
        data[0x100 + offsetof(PropPart, Flags)] = std::byte(PropPart::Scripted);
        RUNNER_CHECK(!PropPlan::Supports(data));
        data = Model();
        data[0x100 + sizeof(PropPart) + offsetof(PropPart, Chain)] = std::byte(1);
        RUNNER_CHECK(!PropPlan::Supports(data));
        data = Model();
        data[0x100 + offsetof(PropPart, Next)] = std::byte(3);
        RUNNER_CHECK(!PropPlan::Supports(data));
        data = Model();
        data[offsetof(PropModel, ShapeCount)] = std::byte(3);
        RUNNER_CHECK(!PropPlan::Supports(data));
        data = Model();
        data[offsetof(PickupModel, LinkCount)] = std::byte(3);
        RUNNER_CHECK(!PropPlan::Supports(data));
        data = Model();
        data[0xC1] = std::byte(5);
        RUNNER_CHECK(!PropPlan::Supports(data));
        data = Model();
        data[0x54] = std::byte(0x11);
        RUNNER_CHECK(!PropPlan::Supports(data));
        data = Model();
        data[0x55] = std::byte(5);
        RUNNER_CHECK(!PropPlan::Supports(data));
        data = Model();
        data[0x59] = std::byte(5);
        RUNNER_CHECK(!PropPlan::Supports(data));
        data = Model();
        std::memset(data.data() + 0x450, 0, sizeof(std::int32_t));
        RUNNER_CHECK(!PropPlan::Supports(data));
        data = Model();
        data[0x404] = std::byte(1);
        RUNNER_CHECK(!PropPlan::Supports(data));
        data = Model();
        std::memset(data.data() + 0x404, 0xFF, 4);
        RUNNER_CHECK(!PropPlan::Supports(data));
        data = Model();
        constexpr std::int16_t Loop = 2;
        std::memcpy(data.data() + 0x100 + 2 * sizeof(PropPart) + offsetof(PropPart, Next), &Loop, sizeof(Loop));
        RUNNER_CHECK(!PropPlan::Supports(data));
        data = Model();
        std::memset(data.data() + 0x100 + offsetof(PropPart, Next), 0xFF, 2);
        RUNNER_CHECK(!PropPlan::Supports(data));
        data = Model();
        data[offsetof(PickupModel, ParameterBytes) + 3] = std::byte(1);
        RUNNER_CHECK(!PropPlan::Supports(data));
        data = Model();
        std::memset(data.data() + 0x400, 0, 8);
        RUNNER_CHECK(!PropPlan::Supports(data));
    }

    /// Both paths must fit an aligned preflight allocation without using the title heap.
    void Construction()
    {
        bjit::guest::Machine machine;
        foundry::GAllocation storage;
        const auto data = Model();
        RUNNER_CHECK(storage.Reserve(machine, data.size()));
        if (!storage)
        {
            return;
        }
        const GPointer<PropModel> prop(storage.GetAddress());
        std::memcpy(prop.As<std::byte>().Get(), data.data(), data.size());
        prop->Parts = (prop.As<std::byte>() + 0x100).As<PropPart>();
        prop->Parents = (prop.As<std::byte>() + 0x400).As<std::int32_t>();
        RUNNER_CHECK(PropPlan::Storage(prop) == 0x770);
        prop.As<PickupModel>()->ParameterBytes = std::numeric_limits<std::uint32_t>::max();
        RUNNER_CHECK(!PropPlan::Storage(prop));
        prop->ComponentCount = prop->ShapeCount = 1;
        prop->Parts[0].States = 1;
        RUNNER_CHECK(PropPlan::Storage(prop) == 0x390);
        prop->ComponentCount = 0;
        RUNNER_CHECK(!PropPlan::Storage(prop));
        RUNNER_CHECK(!PropPlan::Storage(nullptr));
    }

    const Suite Files(BRUNNER_TEST_NAME, "placements", Placements);   ///< Disc ranges and lookup order.
    const Suite Selections(BRUNNER_TEST_NAME, "tickets", Tickets);    ///< Ownership of failed preparations.
    const Suite Release(BRUNNER_TEST_NAME, "retirement", Retirement); ///< Queued readers and persistent bindings.
    const Suite Checks(BRUNNER_TEST_NAME, "models", Models);          ///< Structural and registration checks.
    const Suite Storage(BRUNNER_TEST_NAME, "storage", Construction);  ///< Constructor allocation plans.
}
