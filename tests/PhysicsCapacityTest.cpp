#include <foundry/GAllocation.hpp>
#include <foundry/fixes/PhysicsCapacity.hpp>

#include <bjit/guest/Machine.hpp>
#include <foundry/fixes/detail/PhysicsPool.hpp>
#include <foundry/fixes/detail/Separation.hpp>
#include <runner/tests/Suite.hpp>

#include <limits>

namespace
{
    using foundry::GAllocation;
    using foundry::GPointer;
    using foundry::fixes::PhysicsBudget;
    using foundry::fixes::PhysicsCapacity;
    using foundry::fixes::PhysicsPool;
    using runner::tests::Suite;

    /// All unit counts, including level zero and future authored missions, fit the index format.
    void Budget()
    {
        PhysicsBudget previous;
        for (unsigned count = 0; count <= std::numeric_limits<std::uint8_t>::max(); ++count)
        {
            const auto mission = PhysicsBudget::Mission(static_cast<std::uint8_t>(count));
            RUNNER_CHECK(mission.Total() <= PhysicsBudget::Maximum);
            RUNNER_CHECK(mission.Covers(previous));
            const auto campaign = PhysicsBudget::Campaign(static_cast<std::uint8_t>(count));
            RUNNER_CHECK(campaign.Covers(mission));
            RUNNER_CHECK(campaign.Covers(PhysicsBudget::Mission(7)));
            RUNNER_CHECK(campaign.Total() == PhysicsBudget::Mission(std::max(count, 7u)).Total());
            RUNNER_CHECK(mission.Retained == std::max(count, PhysicsBudget::Banks) - PhysicsBudget::Banks);
            RUNNER_CHECK(mission.ExtraCharacters + PhysicsBudget::Characters == black::CharacterPool::Limit + 1);
            RUNNER_CHECK(mission.ExtraProps == PhysicsBudget::Pickups + mission.Retained * PhysicsBudget::Props);
            previous = mission;
        }

        auto request = PhysicsBudget::Mission(7);
        RUNNER_CHECK(request.Request(400, 3600));
        RUNNER_CHECK(request.Request(1, 0));
        RUNNER_CHECK(request.ExtraCharacters + PhysicsBudget::Characters == 400);
        RUNNER_CHECK(request.ExtraProps + PhysicsBudget::Props == 3600);
        const auto total = request.Total();
        RUNNER_CHECK(!request.Request(UINT32_MAX, UINT32_MAX));
        RUNNER_CHECK(request.Total() == total);
        const auto last = static_cast<std::uint32_t>(PhysicsBudget::Maximum - total) + 3600;
        RUNNER_CHECK(request.Request(0, last));
        RUNNER_CHECK(!request.Request(0, last + 1));
        RUNNER_CHECK(request.Total() == PhysicsBudget::Maximum);
    }

    /// @tparam Collider Character or prop registration checked against its guest storage.
    template <typename Collider>
    void Reuse()
    {
        using Slot = typename PhysicsPool<Collider>::Slot;
        constexpr std::uint32_t Count = 8193;
        bjit::guest::Machine machine;
        GAllocation allocation;
        RUNNER_CHECK(allocation.Reserve(machine, Count * sizeof(Slot)));
        if (!allocation)
        {
            return;
        }
        const GPointer<Slot> slots(allocation.GetAddress());
        PhysicsPool<Collider> pool;
        pool.Reset({ slots.Get(), Count });
        const auto fill = [&](std::uint32_t index)
        {
            const auto record = pool.Acquire();
            RUNNER_CHECK(record && !record->Owner);
            RUNNER_CHECK(record.GetAddress() == (slots + index).GetAddress());
            RUNNER_CHECK(record->Assembly == GPointer<black::PhysicsAssembly>::Of(&slots[index].Assembly));
            RUNNER_CHECK(!record->Assembly->Count && !(record->Assembly.GetAddress() % 16));
            RUNNER_CHECK(pool.Contains(record));
            RUNNER_CHECK(!pool.Contains(record->Assembly.template As<Collider>()));
            record->Owner = decltype(record->Owner)(record.GetAddress());
            record->Assembly->Count = 1;
        };
        for (std::uint32_t i = 0; i < Count; ++i)
        {
            fill(i);
        }
        RUNNER_CHECK(!pool.Available() && !pool.Acquire());
        RUNNER_CHECK(pool.GetEnd() == Count && !pool.Get(Count));
        for (std::uint32_t i = 0; i < Count; i += 2)
        {
            pool.Release(pool.Get(i));
        }
        RUNNER_CHECK(pool.GetEnd() == Count - 1);
        for (std::uint32_t i = 0; i < Count; i += 2)
        {
            RUNNER_CHECK(!pool.Get(i));
            fill(i);
            if (i + 1 < Count)
            {
                RUNNER_CHECK(pool.Get(i + 1)->Assembly->Count == 1);
            }
        }
        RUNNER_CHECK(!pool.Available());
        for (auto i = Count; i; --i)
        {
            pool.Release(pool.Get(i - 1));
        }
        RUNNER_CHECK(!pool.GetEnd() && pool.Available() && !pool.Find());
        RUNNER_CHECK(!pool.Contains(slots.template As<Collider>()));
    }

    /// Both inline pools and the solver itself limit admission when extensions are unavailable.
    void Admission()
    {
        bjit::guest::Machine machine;
        GAllocation allocation;

        struct System
        {
            black::PhysicsSystem Physics; ///< Inline registrations.
            black::PhysicsSolver Solver;  ///< Registration and fixture counts.
            black::PhysicsWorld World;    ///< Rigid body availability.
        };

        RUNNER_CHECK(allocation.Reserve(machine, sizeof(System)));
        if (!allocation)
        {
            return;
        }
        const GPointer<System> data(allocation.GetAddress());
        auto& system = data->Physics;
        RUNNER_CHECK(PhysicsCapacity::GetCharacterCapacity(system) == system.Used.size());
        RUNNER_CHECK(PhysicsCapacity::GetPropCapacity(system) == system.PropUsed.size());
        RUNNER_CHECK(!PhysicsCapacity::CanRegisterCharacter(system) && !PhysicsCapacity::CanRegisterProp(system));
        system.Active = GPointer<black::PhysicsSolver>::Of(&data->Solver);
        data->Solver.World = GPointer<black::PhysicsWorld>::Of(&data->World);
        data->Solver.FixtureCapacity = data->Solver.AssemblyCapacity = PhysicsBudget::Bodies;
        data->World.FreeBodies = 1;
        RUNNER_CHECK(PhysicsCapacity::CanRegisterCharacter(system) && PhysicsCapacity::CanRegisterProp(system));
        system.Used.fill(1);
        RUNNER_CHECK(!PhysicsCapacity::CanRegisterCharacter(system) && PhysicsCapacity::CanRegisterProp(system));
        system.Used.back() = 0;
        system.PropUsed.fill(1);
        RUNNER_CHECK(PhysicsCapacity::CanRegisterCharacter(system) && !PhysicsCapacity::CanRegisterProp(system));
        system.PropUsed.front() = 0;
        data->Solver.FixtureCount = data->Solver.FixtureCapacity;
        RUNNER_CHECK(!PhysicsCapacity::CanRegisterCharacter(system) && !PhysicsCapacity::CanRegisterProp(system));
        data->Solver.FixtureCount = 0;
        data->World.FreeBodies = 0;
        RUNNER_CHECK(!PhysicsCapacity::CanRegisterCharacter(system) && !PhysicsCapacity::CanRegisterProp(system));
    }

    /// Overlapping capsules and sphere pairs must still give the projection loop one finite axis.
    void Overlap()
    {
        using foundry::fixes::CoincidentAxis;
        black::CollisionAxes first = {};
        black::CollisionAxes second = {};
        first.Centre = second.Centre = { -74.f, -3.5f, 35.f, 0.f };
        constexpr black::Vector4 Horizontal = { 1.f, 0.f, 0.f, 0.f };
        RUNNER_CHECK(CoincidentAxis(first, second) == Horizontal);
        first.Centre[2] += .00001f;
        RUNNER_CHECK(CoincidentAxis(first, second)[2] == 1.f);
        first.Centre = second.Centre;
        first.EdgeCount = 1;
        for (auto edge : { black::Vector4{ 0, 1, 0, 0 }, black::Vector4{ 1, 0, 0, 0 }, black::Vector4{ -.3f, -.8f, .5f, 0 } })
        {
            first.Edges[0] = edge;
            const auto normal = CoincidentAxis(first, second);
            RUNNER_CHECK(normal == CoincidentAxis(second, first));
            RUNNER_CHECK(normal[3] == 0 && std::abs(std::hypot(normal[0], normal[1], normal[2]) - 1.f) < 1.e-6f);
            RUNNER_CHECK(std::abs(normal[0] * edge[0] + normal[1] * edge[1] + normal[2] * edge[2]) < 1.e-6f);
            second = first;
            RUNNER_CHECK(CoincidentAxis(first, second) == normal);
            second.EdgeCount = 0;
        }
    }

    const Suite Degenerate(BRUNNER_TEST_NAME, "coincident-shapes", Overlap); ///< No native separating axis.

    const Suite Limits(BRUNNER_TEST_NAME, "budget", Budget);                                  ///< Mission and mod demand.
    const Suite Props(BRUNNER_TEST_NAME, "props", Reuse<black::PropCollider>);                ///< Stable storage and free indices.
    const Suite Characters(BRUNNER_TEST_NAME, "characters", Reuse<black::CharacterCollider>); ///< Independent actor slots.
    const Suite Fallback(BRUNNER_TEST_NAME, "admission", Admission);                          ///< Inline solver limits.
}
