#include <foundry/debug/CollisionScene.hpp>

#include <foundry/GAllocator.hpp>
#include <foundry/black/Character.hpp>
#include <foundry/debug/FlatUnit.hpp>
#include <foundry/debug/FreeCamera.hpp>
#include <foundry/debug/PlayerDirector.hpp>

#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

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

        /// Character support check, immediately after the mission geometry query.
        /// @note USA 0x1DF6AA calls the world trace with mask 0xA1. The caller tests AL and
        /// uses the returned fraction, contact point and material to decide whether to land.
        constexpr game::CodeSite GroundTrace = { { 0x001DF6AF }, "84 C0 8A 8E A0 03 00 00 C6 86 A0 03 00 00 00 0F 84" };

        /// Stack of the vertical support query, including the game's closest intersection.
        /// @note USA 0x1DF69C passes the end and start in ECX and EAX. The result is read
        /// at 0x1DF6DC through 0x1DF815. A static surface has no entity or sector owner.
        struct GroundQuery
        {
            Padding<0x10> Unknown0; ///< Caller scratch.
            black::Vector4 From;    ///< Midpoint of the character.
            black::Vector4 To;      ///< Lower end of the vertical probe.
            black::Vector4 Point;   ///< Nearest intersection.
            black::Vector4 Normal;  ///< Surface normal.
            float Fraction;         ///< Distance along the segment, normalized to its length.
            GPointer<void> Entity;  ///< Optional prop.
            std::uint32_t Material; ///< Surface flags and footstep material.
            std::uint32_t Flags;    ///< Additional hit classification.
            std::int32_t Sector;    ///< Mission sector index or -1.
        };

        static_assert(offsetof(GroundQuery, Point) == 0x30 && offsetof(GroundQuery, Fraction) == 0x50 && offsetof(GroundQuery, Sector) == 0x60);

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

    CollisionScene::CollisionScene(CharacterPlacement& mover, bjit::guest::Machine& cpu) :
        machine(cpu),
        placement(mover)
    {
    }

    void CollisionScene::TraceGround(bjit::hook::InstructionContext& context) const
    {
        using bjit::guest::Register;
        auto& ray = *bjit::guest::ToPointer<GroundQuery>(context.GetRegister(Register::ESP));
        auto& result = context.GetRegister(Register::EAX);
        const auto& start = ray.From;
        const float length = start[1] - ray.To[1];
        if (!(length > 0.f))
        {
            return;
        }
        float nearest = (result & 0xFFu) ? ray.Fraction : 1.f;
        for (const auto& entry : entries)
        {
            // The character's ground probe visits level sectors and props. Test the
            // same local footprint as the solver, including the rotation at registration.
            const auto& centre = entry.Start;
            const auto& half = entry.Half;
            const float x = start[0] - centre[0];
            const float z = start[2] - centre[2];
            if (!entry.Fixed || std::abs(entry.Cosine * x - entry.Sine * z) > half[0] || std::abs(entry.Sine * x + entry.Cosine * z) > half[2])
            {
                continue;
            }
            const float top = centre[1] + half[1];
            const float fraction = (start[1] - top) / length;
            if (!(fraction >= 0.f && fraction < nearest) || !entry.Linked())
            {
                continue;
            }
            nearest = fraction;
            ray.Point = { start[0], top, start[2], 0.f };
            ray.Normal = { 0.f, 1.f, 0.f, 0.f };
            ray.Fraction = fraction;
            ray.Entity = nullptr;
            ray.Material = 0;
            ray.Flags = {};
            ray.Sector = -1;
            result = (result & ~0xFFu) | 1u;
        }
    }

    void CollisionScene::ReleaseGround()
    {
        if (std::ranges::none_of(entries, &Entry::Fixed))
        {
            ground.reset();
        }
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
        storage.Fixture.Basis[0] = { Cosine, 0.f, -Sine, 0.f };
        storage.Fixture.Basis[1] = { 0.f, 1.f, 0.f, 0.f };
        storage.Fixture.Basis[2] = { Sine, 0.f, Cosine, 0.f };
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
        return Add(position, half, fixed, 0.f);
    }

    std::uint32_t CollisionScene::Add(black::Vector3 position, black::Vector3 half, bool fixed, float yaw)
    {
        const auto solver = CurrentSolver();
        if (!PlayerDirector::GetPlayer() || !Valid(position) || !std::isfinite(yaw) || !std::ranges::all_of(half, [](float extent)
        {
            return extent >= .05f && extent <= 16.f;
        }) ||
            entries.size() >= Limit || !solver || !solver->World || !solver->Assemblies || !solver->Occupied || solver->AssemblyCount + Reserve >= solver->AssemblyCapacity || solver->FixtureCount + Reserve >= solver->FixtureCapacity || solver->World->FreeBodies <= Reserve || !black::PhysicsAssembly::Construct || !black::PhysicsAssembly::Wake || !black::PhysicsSolver::Attach || !black::PhysicsSolver::Detach || !black::ShapeMethods::Box || black::ShapeMethods::Box->Kind != 4)
        {
            return 0;
        }
        if (fixed && !ground && !game::Present(game::CodeSearch(machine), "scene ground", std::array{ GroundTrace }))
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
        if (fixed && !ground)
        {
            ground.emplace(machine).HookInstruction(GroundTrace.Address, [this](bjit::hook::InstructionContext& context)
            {
                TraceGround(context);
            });
        }
        const auto data = (allocation + ((0u - allocation.GetAddress()) & Mask)).As<Storage>();
        std::construct_at(data.Get());
        auto& entry = entries.emplace_back(next++, allocation, data, solver, solver->World, position, half, fixed, std::cos(yaw), std::sin(yaw));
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
        ReleaseGround();
        return true;
    }

    std::vector<BoxState> CollisionScene::GetBoxes() const
    {
        std::vector<BoxState> boxes;
        ReadBoxes(boxes);
        return boxes;
    }

    void CollisionScene::ReadBoxes(std::vector<BoxState>& boxes) const
    {
        boxes.clear();
        boxes.reserve(entries.size());
        for (const auto& entry : entries)
        {
            if (entry.Linked() && entry.Data->Fixture.Body)
            {
                const auto& body = *entry.Data->Fixture.Body;
                boxes.push_back({ entry.ID, body.Position, body.Orientation, entry.Half, entry.Fixed, entry.ID == floor });
            }
        }
    }

    bool CollisionScene::IsActive() const noexcept
    {
        return floor != 0;
    }

    bool CollisionScene::Start(std::optional<float> facing)
    {
        auto* player = PlayerDirector::GetPlayer();
        const auto view = FreeCamera::GetView();
        if (!player || !view || !entries.empty())
        {
            return false;
        }
        origin = { player->Position[0], player->Position[1], player->Position[2] };
        originalHeading = view->GetHeading();
        heading = facing.value_or(originalHeading);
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

    bool CollisionScene::StartLevel()
    {
        auto* player = PlayerDirector::GetPlayer();
        const auto view = FreeCamera::GetView();
        if (!player || !view || !entries.empty())
            return false;
        origin = { player->Position[0], player->Position[1], player->Position[2] };
        heading = view->GetHeading();
        floor = Add({ 0.f, -.3f, 0.f }, { FlatUnit::Radius, .3f, FlatUnit::Radius }, true);
        level = floor != 0;
        return level;
    }

    void CollisionScene::ClearExperiment()
    {
        if (!level)
        {
            Clear();
            return;
        }
        while (entries.size() > 1)
        {
            entries.back().Release();
            entries.pop_back();
        }
        PlacePlayer();
    }

    bool CollisionScene::PlacePlayer()
    {
        auto* player = PlayerDirector::GetPlayer();
        auto mark = origin;
        if (!level)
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
        if (!level && floor && !entries.empty() && entries.front().Linked())
        {
            if (auto* player = PlayerDirector::GetPlayer())
            {
                placement.Move(*player, origin, originalHeading);
            }
        }
        for (auto it = entries.rbegin(); it != entries.rend(); ++it)
        {
            it->Release();
        }
        entries.clear();
        ground.reset();
        floor = 0;
        level = false;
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
        if (floor && PlayerDirector::GetPlayer()->Position[1] < entries.front().Start[1] - 3.f)
        {
            PlacePlayer();
        }
    }
}
