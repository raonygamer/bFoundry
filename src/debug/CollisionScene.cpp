#include <foundry/debug/CollisionScene.hpp>

#include <foundry/GAllocator.hpp>
#include <foundry/black/Character.hpp>
#include <foundry/debug/FreeCamera.hpp>
#include <foundry/debug/PlayerDirector.hpp>

#include <algorithm>
#include <cmath>
#include <memory>

namespace foundry::debug
{
    namespace
    {
        constexpr float Elevation = 24.f;     ///< Vertical separation from mission geometry.
        constexpr std::uint32_t Reserve = 12; ///< Leave room for mission actors and debris.
        constexpr std::size_t Limit = 24;     ///< Maximum simultaneous test fixtures.

        /// @return The current mission solver, never a cached world.
        GPointer<black::PhysicsSolver> CurrentSolver()
        {
            const auto* system = black::PhysicsSystem::Current ? black::PhysicsSystem::Get() : nullptr;
            return system ? system->Active : nullptr;
        }

        /// @param position Proposed world location.
        /// @return False for invalid values or points beyond the playable coordinate range.
        bool Valid(black::Vector3 position)
        {
            return std::ranges::all_of(position, [](float value)
            {
                return std::abs(value) < 10000.f;
            });
        }
    }

    /// The guest constructor uses the bytes after the header as an aligned fixture arena.
    struct alignas(16) CollisionScene::Storage
    {
        black::PhysicsAssembly Assembly;     ///< Solver registration.
        black::PhysicsFixture Fixture;       ///< Inline arena for one body.
        black::PhysicsDefinition Definition; ///< One-body description.
        black::BodyDefinition Rigid;         ///< Mass properties referenced for the body's lifetime.
        black::CollisionBox Box;             ///< Solid box in fixture-local space.
    };

    CollisionScene::CollisionScene(CharacterPlacement& mover) :
        placement(mover)
    {
    }

    bool CollisionScene::Entry::Linked() const
    {
        if (!Solver || CurrentSolver() != Solver || Solver->World != World || !Solver->Assemblies || !Solver->Occupied)
        {
            return false;
        }
        const auto index = Data->Assembly.Index;
        return index < Solver->AssemblyCapacity && (Solver->Occupied[index / 32] & (1u << (index % 32))) && Solver->Assemblies[index].Get() == &Data->Assembly;
    }

    void CollisionScene::Entry::Attach()
    {
        static_assert(offsetof(Storage, Fixture) == 0x20 && offsetof(Storage, Definition) == 0x90);
        Storage& storage = *Data;
        storage = {};
        auto& shape = storage.Box;
        for (std::size_t axis = 0; axis < 4; ++axis)
        {
            shape.Transform[axis][axis] = 1.f;
        }
        shape.Half = Half;
        shape.Methods = black::ShapeMethods::Box.GetPointer();
        shape.Flags = 1;
        auto& body = storage.Rigid;
        body.Shape = GPointer<black::CollisionBox>::Of(&shape);
        body.Mass = 10.f;
        body.InverseMass = 1.f / body.Mass;
        for (std::size_t axis = 0; axis < 3; ++axis)
        {
            const auto b = Half[(axis + 1) % 3];
            const auto c = Half[(axis + 2) % 3];
            body.InverseInertia[axis] = 3.f / (body.Mass * (b * b + c * c));
        }
        body.Motion = { 1.f, .1f, .01f, .01f };
        body.Surface = { .4f, .4f, .1f };
        storage.Definition.Count = 1;
        storage.Definition.Bodies = GPointer<black::BodyDefinition>::Of(&body);
        const auto assembly = GPointer<black::PhysicsAssembly>::Of(&storage.Assembly);
        black::PhysicsAssembly::Construct(assembly, GPointer<black::PhysicsDefinition>::Of(&storage.Definition));
        assembly->Layer = 8;
        storage.Fixture.Position = Start;
        black::PhysicsSolver::Attach(Solver, assembly, Fixed ? 1u : 2u);
        if (!Fixed)
        {
            black::PhysicsAssembly::Wake(assembly);
        }
    }

    void CollisionScene::Entry::Release()
    {
        if (Linked())
        {
            black::PhysicsSolver::Detach(Solver, GPointer<black::PhysicsAssembly>::Of(&Data->Assembly));
        }
        GAllocator::Free(Allocation);
    }

    std::uint32_t CollisionScene::Add(black::Vector3 position, black::Vector3 half, bool fixed)
    {
        const auto solver = CurrentSolver();
        if (!PlayerDirector::GetPlayer() || !Valid(position) || !std::ranges::all_of(half, [](float extent)
        {
            return extent >= .05f && extent <= 16.f;
        }) ||
            entries.size() >= Limit || !solver || !solver->World || !solver->Assemblies || !solver->Occupied || solver->AssemblyCount + Reserve >= solver->AssemblyCapacity || solver->FixtureCount + Reserve >= solver->FixtureCapacity || solver->World->FreeBodies <= Reserve || !black::PhysicsAssembly::Construct || !black::PhysicsAssembly::Wake || !black::PhysicsSolver::Attach || !black::PhysicsSolver::Detach || !black::ShapeMethods::Box || black::ShapeMethods::Box->Kind != 4)
        {
            return 0;
        }
        entries.reserve(Limit);
        constexpr std::uint32_t Mask = alignof(Storage) - 1;
        const auto allocation = GAllocator::Allocate<std::byte>(sizeof(Storage) + Mask);
        if (!allocation)
        {
            return 0;
        }
        const auto data = (allocation + ((0u - allocation.GetAddress()) & Mask)).As<Storage>();
        std::construct_at(data.Get());
        auto& entry = entries.emplace_back(next++, allocation, data, solver, solver->World, position, half, fixed);
        entry.Attach();
        return entry.ID;
    }

    bool CollisionScene::Move(std::uint32_t id, black::Vector3 position)
    {
        const auto entry = std::ranges::find(entries, id, &Entry::ID);
        if (entry == entries.end() || id == floor || !Valid(position) || !entry->Linked())
        {
            return false;
        }
        black::PhysicsSolver::Detach(entry->Solver, GPointer<black::PhysicsAssembly>::Of(&entry->Data->Assembly));
        entry->Start = position;
        entry->Attach();
        return true;
    }

    bool CollisionScene::Remove(std::uint32_t id)
    {
        const auto entry = std::ranges::find(entries, id, &Entry::ID);
        if (entry == entries.end() || id == floor)
        {
            return false;
        }
        entry->Release();
        entries.erase(entry);
        return true;
    }

    std::vector<BoxState> CollisionScene::GetBoxes() const
    {
        std::vector<BoxState> boxes;
        boxes.reserve(entries.size());
        for (const auto& entry : entries)
        {
            if (entry.Linked() && entry.Data->Fixture.Body)
            {
                const auto& body = *entry.Data->Fixture.Body;
                boxes.push_back({ entry.ID, body.Position, body.Orientation, entry.Half, entry.Fixed, entry.ID == floor });
            }
        }
        return boxes;
    }

    bool CollisionScene::IsActive() const noexcept
    {
        return floor != 0;
    }

    bool CollisionScene::Start()
    {
        auto* player = PlayerDirector::GetPlayer();
        const auto view = FreeCamera::GetView();
        if (!player || !view || !entries.empty())
        {
            return false;
        }
        origin = { player->Position[0], player->Position[1], player->Position[2] };
        heading = view->GetHeading();
        auto centre = origin;
        centre[1] += Elevation;
        floor = Add(centre, { 12.f, .3f, 12.f }, true);
        if (!floor)
        {
            return false;
        }
        if (!PlacePlayer())
        {
            Clear();
            return false;
        }
        return true;
    }

    bool CollisionScene::PlacePlayer()
    {
        auto* player = PlayerDirector::GetPlayer();
        auto mark = origin;
        mark[1] += Elevation + .6f;
        return player && placement.Move(*player, mark, heading);
    }

    bool CollisionScene::Reset()
    {
        if (entries.empty() || !std::ranges::all_of(entries, &Entry::Linked))
        {
            return false;
        }
        for (auto& entry : entries)
        {
            if (!entry.Fixed)
            {
                black::PhysicsSolver::Detach(entry.Solver, GPointer<black::PhysicsAssembly>::Of(&entry.Data->Assembly));
                entry.Attach();
            }
        }
        return !floor || PlacePlayer();
    }

    void CollisionScene::Clear()
    {
        if (floor && !entries.empty() && entries.front().Linked())
        {
            if (auto* player = PlayerDirector::GetPlayer())
            {
                placement.Move(*player, origin, heading);
            }
        }
        for (auto it = entries.rbegin(); it != entries.rend(); ++it)
        {
            it->Release();
        }
        entries.clear();
        floor = 0;
    }

    void CollisionScene::Frame()
    {
        if (entries.empty())
        {
            return;
        }
        if (!PlayerDirector::GetPlayer() || !std::ranges::all_of(entries, &Entry::Linked))
        {
            Clear();
            return;
        }
        if (floor && PlayerDirector::GetPlayer()->Position[1] < origin[1] + Elevation - 3.f)
        {
            PlacePlayer();
        }
    }
}
