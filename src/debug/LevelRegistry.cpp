#include <algorithm>
#include <bit>
#include <cmath>
#include <foundry/GAllocator.hpp>
#include <foundry/Logger.hpp>
#include <foundry/Runner.hpp>
#include <foundry/black/Equipment.hpp>
#include <foundry/black/Physics.hpp>
#include <foundry/black/PickupManager.hpp>
#include <foundry/debug/FlatUnit.hpp>
#include <foundry/debug/FreeCamera.hpp>
#include <foundry/debug/LevelRegistry.hpp>
#include <foundry/debug/PlayerDirector.hpp>
#include <foundry/debug/PropDirector.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>
#include <numeric>

namespace foundry::debug
{
    namespace
    {
        /// @param point Deck-relative position.
        /// @return Whether the centre is inside the playable deck.
        bool OnDeck(const black::Vector3& point)
        {
            return std::abs(point[0]) < FlatUnit::Radius && std::abs(point[2]) < FlatUnit::Radius && point[1] >= 0.f && point[1] <= 16.f;
        }

        /// @return Whether both registration and cleanup are available in this release.
        bool SupportsProps() noexcept
        {
            return black::UnitProp::Attach && black::UnitProp::RegisterPhysics && black::UnitProp::Detach && black::PhysicsSystem::Current;
        }

        /// @param world Live checkerboard world.
        /// @param model Index of the native model.
        /// @param index One-based spare index in its pool.
        /// @return Only a matching spare with no mission binding.
        black::UnitProp* Spare(black::World& world, unsigned model, unsigned index) noexcept
        {
            const auto& slot = world.Slots[world.GetSlot()];
            if (world.Level != 0 || world.Unit != 1 || world.Transition || !slot.Active || !slot.Compact || !slot.Compound ||
                slot.CompactCount != FlatUnit::Reserve + 1 || slot.CompoundCount != FlatUnit::Reserve + 1 || model > 1)
                return nullptr;
            auto& prop = model == 0 ? slot.Compact[index].Object : slot.Compound[index].Object;
            if (!prop.Placement || !prop.Model || !prop.Methods || !prop.Methods->Reset || !prop.Methods->SkipPhysics || prop.Binding ||
                prop.Key[0] != index * 2 + model || prop.Key[1] != FlatUnit::ReserveKey || prop.Placement->Keys[2] != prop.Key[0] || prop.Placement->Keys[3] != prop.Key[1])
                return nullptr;
            return &prop;
        }
    }

    void LevelRegistry::Install(HookGroup& hooks)
    {
        equipment.Install(hooks);
        // Both callbacks have just fetched the completed job into EAX. The title has
        // not yet relocated any offsets or allocated the unit's objects.
        constexpr std::array<game::CodeSite, 2> Sites = { { { { 0x1D6204 }, "53 55 8B 6C 24 10 56 8B B0 18 01 00 00 57 89 75 0C" },
                                                            { { 0x1DAF14 }, "53 8B 5C 24 0C 56 8B B0 18 01 00 00 89 73 10" } } };
        // AL at these two tests is the title's force-reload flag. The release path
        // drops its reference but retains the relocated unit under the disc ID.
        constexpr std::array<game::CodeSite, 2> Reload = { { { { 0x1EB875 }, "84 C0 74 21 8B 0D ? ? ? ? 66 0F BE B1 EC 5A 00 00" },
                                                             { { 0x1EB988 }, "84 C0 8B 1D ? ? ? ? 74 15 8B D5 E8 ? ? ? ? BF 0A 00 00 00" } } };
        const game::CodeSearch code(*GetRunner().Machine);
        if (!game::Present(code, "flat unit", Sites) || !game::Present(code, "unit cache", Reload))
            return;
        for (std::size_t i = 0; i < Sites.size(); ++i)
        {
            hooks.HookInstruction(Reload[i].Address, [this, i](bjit::hook::InstructionContext& context)
            {
                const auto* world = black::World::Current ? black::World::Get() : nullptr;
                if (!world || world->Level != 0)
                    return;
                const bool flat = flatID.load() != 0;
                if (flat != (i == 0 ? geometry : script))
                    context.GetRegister(bjit::guest::Register::EAX) |= 1u;
            });
            hooks.HookInstruction(Sites[i].Address, [this, i](bjit::hook::InstructionContext& context)
            {
                const auto* world = black::World::Current ? black::World::Get() : nullptr;
                const auto* job = bjit::guest::ToPointer<black::StreamJob>(context.GetRegister(bjit::guest::Register::EAX));
                if (!world || world->Level != 0 || !job || !job->Buffer)
                    return;
                const std::span<std::byte> bytes(job->Buffer.Get(), job->BytesRead);
                auto& converted = i == 0 ? geometry : script;
                converted = false;
                const auto id = flatID.load();
                if (!id)
                    return;
                converted = i == 0 ? FlatUnit::Geometry(bytes, SupportsProps()) : FlatUnit::Script(bytes);
                Logger::Info("levels: level {} {} {}, {} bytes", id, i == 0 ? "geometry" : "script", converted ? "rebuilt" : "unsupported", bytes.size());
            });
        }
        installed = true;
    }

    LevelRegistry::LevelRegistry()
    {
        Level board = { 9, "Checkerboard", 0, {}, {} };
        board.Boxes = {
            { { -4.f, .5f, 3.f }, { 1.f, .5f, 1.f }, true },
            { { 4.f, 1.f, 3.f }, { 1.f, 1.f, 1.f }, true },
            { { 0.f, 1.2f, 5.f }, { .5f, .5f, .5f }, false },
            { { 0.f, 2.4f, 5.f }, { .5f, .5f, .5f }, false },
        };
        for (int step = 0; step < 4; ++step)
        {
            const auto height = .15f * static_cast<float>(step + 1);
            board.Boxes.push_back({ { -3.f, height, -4.f - static_cast<float>(step) }, { 1.f, height, .5f }, true });
        }
        for (const float edge : { -11.8f, 11.8f })
        {
            board.Boxes.push_back({ { edge, 1.75f, 0.f }, { .2f, 1.75f, 12.f }, true });
            board.Boxes.push_back({ { 0.f, 1.75f, edge }, { 11.6f, 1.75f, .2f }, true });
        }
        board.Pickups = { { 0, 0, { -1.5f, .15f, 2.f } }, { 1, 0, { 1.5f, .15f, 2.f } } };
        Register(std::move(board));
    }

    bool LevelRegistry::Register(Level level)
    {
        if (level.ID < 9 || level.ID == UINT8_MAX || level.Name.empty() || level.Resources > 8 || level.Resources == 2 ||
            level.Boxes.size() > 23 || level.Pickups.size() > 32)
            return false;
        for (const auto& box : level.Boxes)
        {
            if (!OnDeck(box.Centre) || !std::ranges::all_of(box.Half, [](float extent)
            {
                return extent >= .05f && extent <= 16.f;
            }))
                return false;
        }
        for (const auto& pickup : level.Pickups)
        {
            if (!OnDeck(pickup.Position) || pickup.Kind > 4 || pickup.Variant > 255)
                return false;
        }
        if (!entries.try_emplace(level.ID, std::move(level)).second)
            return false;
        ++revision;
        return true;
    }

    bool LevelRegistry::Unregister(std::uint8_t id)
    {
        if (id == 9 || (selected && selected->ID == id) || !entries.erase(id))
            return false;
        ++revision;
        return true;
    }

    const Level* LevelRegistry::Find(std::uint8_t id) const noexcept
    {
        const auto it = entries.find(id);
        return it == entries.end() ? nullptr : &it->second;
    }

    std::uint8_t LevelRegistry::Current() const noexcept
    {
        if (selected)
            return selected->ID;
        const auto* game = black::Game::Current ? black::Game::Get() : nullptr;
        return game ? game->Level : UINT8_MAX;
    }

    black::World* LevelRegistry::Ready() noexcept
    {
        const auto* game = black::Game::Current ? black::Game::Get() : nullptr;
        auto* world = black::World::Current ? black::World::Get() : nullptr;
        if (!game || !game->IsInMission() || game->Next || !world || world->LoadState != black::UnitSlot::Ready ||
            !world->Definition || world->Level != game->Level || world->Definition->Level != world->Level ||
            world->Unit < 1 || world->Unit > world->Definition->UnitCount)
            return nullptr;
        const auto& slot = world->Slots[world->GetSlot()];
        return slot.Stage && slot.Resident == world->Unit && slot.State == black::UnitSlot::Ready && slot.IsSettled() ? world : nullptr;
    }

    void LevelRegistry::Select(const Level* level) noexcept
    {
        selected = level;
        loaded = false;
        flatID = level && level->Resources == 0 ? level->ID : 0;
    }

    std::uint8_t LevelRegistry::Prepare(std::uint8_t id) noexcept
    {
        Select(Find(id));
        fromMenu = black::Game::Get()->IsInFrontEnd();
        return selected ? selected->Resources : id;
    }

    void LevelRegistry::Frame(CollisionScene& scene)
    {
        if (!selected)
            return;
        const auto* game = black::Game::Get();
        if (!game || game->Level != selected->Resources || (game->IsInFrontEnd() && !fromMenu))
        {
            scene.Clear();
            Select(nullptr);
            return;
        }
        if (!Ready())
        {
            if (loaded && (game->Next || !black::World::Get()))
            {
                scene.Clear();
                loaded = false;
            }
            return;
        }
        fromMenu = false;
        if (loaded)
        {
            if (!scene.IsActive())
                Select(nullptr);
            return;
        }
        if (!PlayerDirector::GetPlayer() || !FreeCamera::GetView())
            return;
        const auto abort = [this, &scene]
        {
            const bool restore = selected->Resources == 0 && (geometry || script);
            scene.Clear();
            Select(nullptr);
            if (restore && black::Mission::Restart)
            {
                auto& title = *black::Game::Get();
                title.NewMission = 1;
                title.Stage = 1;
                black::Mission::Restart(GPointer<const char>());
            }
        };
        if (selected->Resources == 0 && (!geometry || !script))
        {
            Logger::Info("levels: level {} unit conversion incomplete", selected->ID);
            abort();
            return;
        }
        if (!(selected->Resources == 0 ? scene.StartLevel() : scene.Start(0.f)))
        {
            Logger::Info("levels: level {} floor creation failed", selected->ID);
            abort();
            return;
        }
        const auto fixtures = scene.GetBoxes();
        if (fixtures.empty())
        {
            abort();
            return;
        }
        const auto& floor = fixtures.front();
        const auto position = [&floor](black::Vector3 local)
        {
            for (std::size_t i = 0; i < 3; ++i)
                local[i] += floor.Position[i];
            local[1] += floor.Half[1];
            return local;
        };
        for (const auto& box : selected->Boxes)
        {
            if (!scene.Add(position(box.Centre), box.Half, box.Fixed))
            {
                Logger::Info("levels: level {} insufficient solver capacity", selected->ID);
                abort();
                return;
            }
        }
        unsigned spawned = 0;
        for (auto pickup : selected->Pickups)
        {
            pickup.Position = position(pickup.Position);
            if (Spawn(pickup))
                ++spawned;
        }
        loaded = true;
        ClearProps();
        Logger::Info("levels: level {} {} ready, {} fixtures and {} pickups", selected->ID, selected->Name, selected->Boxes.size() + 1, spawned);
    }

    unsigned LevelRegistry::AvailableProps(unsigned model) const noexcept
    {
        auto* world = Ready();
        if (!loaded || !selected || !world || !geometry || !script || !SupportsProps())
            return 0;
        unsigned count = 0;
        for (unsigned index = 1; index <= FlatUnit::Reserve; ++index)
            if (const auto* prop = Spare(*world, model, index); prop && !prop->Active && !prop->Physics)
                ++count;
        return count;
    }

    bool LevelRegistry::PlaceProp(unsigned model, const black::Vector3& position)
    {
        if (!OnDeck(position) || !AvailableProps(model) || !*black::PhysicsSystem::Current)
            return false;
        auto& world = *Ready();
        for (unsigned index = 1; index <= FlatUnit::Reserve; ++index)
        {
            auto* prop = Spare(world, model, index);
            if (!prop || prop->Active || prop->Physics)
                continue;
            prop->Placement->Matrix[3] = { position[0], position[1] + (model == 0 ? .3f : .5f), position[2], 0.f };
            PropDirector::Show(*prop);
            return true;
        }
        return false;
    }

    void LevelRegistry::ClearProps()
    {
        auto* world = Ready();
        if (!loaded || !selected || !world || !geometry || !script || !SupportsProps())
            return;
        for (unsigned model = 0; model < 2; ++model)
            for (unsigned index = 1; index <= FlatUnit::Reserve; ++index)
                if (auto* prop = Spare(*world, model, index))
                    PropDirector::Hide(*prop);
    }

    bool LevelRegistry::Spawn(const LevelPickup& pickup)
    {
        return PlacePickup(pickup, nullptr);
    }

    bool LevelRegistry::Drop(const LevelPickup& pickup, const PickupMotion& motion)
    {
        const auto system = black::PhysicsSystem::Current ? *black::PhysicsSystem::Current : nullptr;
        const auto solver = system ? system->Active : nullptr;
        if (!std::isfinite(motion.Heading) || !std::isfinite(motion.Roll) || !black::PickupManager::Drop || !solver || !solver->World || !solver->World->FreeBodies || solver->AssemblyCount >= solver->AssemblyCapacity ||
            solver->FixtureCount >= solver->FixtureCapacity)
            return false;
        for (unsigned i = 0; i < 3; ++i)
            if (!std::isfinite(motion.Linear[i]) || !std::isfinite(motion.Angular[i]))
                return false;
        return PlacePickup(pickup, &motion);
    }

    bool LevelRegistry::PlacePickup(const LevelPickup& pickup, const PickupMotion* motion)
    {
        using Manager = black::PickupManager;
        constexpr std::array<unsigned, 5> Order = { 2, 1, 0, 3, 4 };
        if (!Ready() || !Manager::Current || !Manager::Spawn || pickup.Kind >= Order.size() ||
            !std::ranges::all_of(pickup.Position, [](float v)
        {
            return std::isfinite(v) && std::abs(v) < 100000.f;
        }))
            return false;
        const auto manager = *Manager::Current;
        if (!manager || !manager->Catalog || !manager->Models)
            return false;
        const auto& counts = manager->Catalog->Counts;
        const auto table = Order[pickup.Kind];
        if (pickup.Variant >= counts[table])
            return false;
        const auto index = std::accumulate(counts.begin(), counts.begin() + table, pickup.Variant);
        const auto free = std::ranges::count(manager->Occupied, 0);
        if (index > 255 || !free || (pickup.Kind == 2 && !equipment.Supply(*manager, pickup.Variant)) || !manager->Models[index])
            return false;

        // Both velocity loads use movaps. Keep the pose and both vectors
        // in a single aligned title allocation until the call returns.
        struct Placement
        {
            black::CameraMatrix Frame; ///< Initial pose.
            black::Vector4 Linear;     ///< Consumed by 0xDC100.
            black::Vector4 Angular;    ///< Consumed by 0xDC070.
        };

        constexpr std::uint32_t Mask = 15;
        const auto block = GAllocator::Allocate<std::byte>(sizeof(Placement) + Mask);
        if (!block)
            return false;
        const auto args = (block + ((0u - block.GetAddress()) & Mask)).As<Placement>();
        *args = {};
        const auto matrix = GPointer<black::CameraMatrix>::Of(&args->Frame);
        matrix->Right.Direction[0] = 1.f;
        matrix->Up.Direction[1] = 1.f;
        matrix->Forward.Direction[2] = 1.f;
        matrix->Position.Direction = pickup.Position;
        matrix->Position.Flags = std::bit_cast<std::uint32_t>(1.f);
        if (motion)
        {
            const auto x = std::sin(motion->Heading), z = std::cos(motion->Heading);
            const auto s = std::sin(motion->Roll), c = std::cos(motion->Roll);
            matrix->Right.Direction = { z * c, s, -x * c };
            matrix->Up.Direction = { -z * s, c, x * s };
            matrix->Forward.Direction = { x, 0.f, z };
            std::ranges::copy(motion->Linear, args->Linear.begin());
            std::ranges::copy(motion->Angular, args->Angular.begin());
            Manager::Drop(manager, pickup.Kind, pickup.Variant, matrix, GPointer<black::Vector4>::Of(&args->Linear), GPointer<black::Vector4>::Of(&args->Angular));
        }
        else
            Manager::Spawn(manager, pickup.Kind, pickup.Variant, matrix);
        GAllocator::Free(block);
        return std::ranges::count(manager->Occupied, 0) < free;
    }
}
