#include <foundry/fixes/UnitResidency.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Logger.hpp>
#include <foundry/Runner.hpp>
#include <foundry/black/AI.hpp>
#include <foundry/black/Equipment.hpp>
#include <foundry/fixes/PhysicsCapacity.hpp>
#include <foundry/fixes/detail/UnitAmbience.hpp>
#include <foundry/fixes/detail/UnitDispatch.hpp>
#include <foundry/fixes/detail/UnitNavigation.hpp>
#include <foundry/fixes/detail/UnitStorage.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <algorithm>
#include <atomic>
#include <memory>
#include <new>

namespace foundry::fixes
{
    namespace
    {
        using black::LevelArena;
        using black::LevelMemory;
        using black::MissionObjects;
        using black::PhysicsAssembly;
        using black::PhysicsGroup;
        using black::PhysicsSolver;
        using black::PhysicsSystem;
        using black::SceneEffects;
        using black::UnitEffects;
        using black::UnitSlot;
        using black::World;
        using detail::UnitAmbience;
        using detail::UnitDispatch;
        using detail::UnitGeneration;
        using detail::UnitNavigation;
        using detail::UnitStorage;

        /// The deactivator still runs at every handover. These three regions remove
        /// the scenery, its individual props and static fixtures.
        constexpr game::CodeSite UnlinkSectors = { 0x001EB223, "66 39 98 90 00 00 00 76 34 33 F6 8B FF 8B 55 14" };
        /// First instruction after the sector loop, before retiring the unit's actors.
        constexpr game::CodeSite EndScript = { 0x001EB260, "A1 ? ? ? ? 8B 90 74 10 02 00 8D 88 D8 0F 02 00" };
        /// Start of the compact and compound prop removal loops.
        constexpr game::CodeSite UnlinkProps = { 0x001EB293, "8B 45 30 33 DB 85 C0 7E 2E 89 5C 24 14 8B 75 18" };
        /// Resume cleanup of transient objects after the persistent props.
        constexpr game::CodeSite RemoveDebris = { 0x001EB30A, "33 F6 8D 64 24 00 8B 55 28 A1 ? ? ? ? 6A 01 52" };
        /// Remove the slot's physics registrations from the active solver.
        constexpr game::CodeSite UnlinkBodies = { 0x001EB344, "8B 0D ? ? ? ? 51 8B C5 E8 ? ? ? ? 8B 55 0C" };
        /// Resume the unit's effect and audio cleanup after the static bodies.
        constexpr game::CodeSite RemoveSound = { 0x001EB352, "8B 55 0C 8B 52 34 85 D2 8B 35 ? ? ? ? 74 0B" };

        /// @return The resource manager whose address is also the title's string-table root.
        GPointer<black::Resources> GetResources() noexcept
        {
            return GPointer<black::Resources>(*black::StringTable::Current);
        }

        /// @param solver Solver being torn down.
        /// @param assembly One mesh or group, possibly never registered.
        /// @note Matches the membership checks at 0xDC330 before detachment.
        void Detach(GPointer<PhysicsSolver> solver, GPointer<PhysicsAssembly> assembly)
        {
            if (assembly && assembly->Index < solver->AssemblyCapacity && solver->Assemblies[assembly->Index] == assembly && (solver->Occupied[assembly->Index / 32] & (1u << (assembly->Index % 32))))
            {
                PhysicsSolver::Detach(solver, assembly);
            }
        }

        /// One mesh registration with its inline fixture (0xE027F).
        struct alignas(16) Mesh
        {
            PhysicsAssembly Assembly;      ///< Header the solver links.
            black::PhysicsFixture Fixture; ///< Points at the mesh in the active or retained slot.
        };

        static_assert(sizeof(Mesh) == 0x90 && offsetof(Mesh, Fixture) == 0x20);

        /// Permanent addresses for both sides of a handover. Neither the old fixtures nor
        /// their live bodies move. The next unit starts with new, unregistered assemblies.
        struct Replacement
        {
            PhysicsGroup Previous;                                   ///< Old group, still used by the earlier compound props.
            std::array<GPointer<PhysicsAssembly>, 4> PreviousMeshes; ///< Previous static bodies.
            PhysicsGroup Fresh;                                      ///< Empty group constructed for the next unit.
            std::array<Mesh, 4> Meshes;                              ///< New mesh registrations.
            LevelArena Arena;                                        ///< Private destination for the five allocations in the group constructor.
        };

        /// Restores the job's own allocation context even if a title call exits early.
        class Selection
        {
        public:
            /// @param memory Disc thread's level allocator.
            /// @param destination Prechecked guest storage owned by the new group.
            Selection(LevelMemory& memory, LevelArena& destination) noexcept :
                allocator(memory),
                previous(memory.Selected)
            {
                allocator.Selected = GPointer<LevelArena>::Of(&destination);
            }

            /// Returns subsequent stream allocations to the unit.
            ~Selection()
            {
                allocator.Selected = previous;
            }

            /// The allocator has a single owner during this scope.
            Selection(const Selection&) = delete;
            /// The selection cannot be transferred.
            Selection& operator=(const Selection&) = delete;

        private:
            LevelMemory& allocator;        ///< Loader context for the current job.
            GPointer<LevelArena> previous; ///< Original geometry arena.
        };

        /// @param capacity Maximum compound shapes assigned to one group.
        /// @return Bytes consumed at 0xDECBC, 0xDECF5, 0xDED74, 0xDEDC2 and 0xDEE29.
        /// @note The member list uses eight bytes per member. 0x7B8C0 measures the one-body
        ///       definition, 0x6FF10 the compound shape table and 0x7BA80 its assembly.
        constexpr std::uint32_t GroupBytes(std::uint16_t capacity) noexcept
        {
            constexpr auto Align = [](std::uint32_t bytes)
            {
                return (bytes + 15) & ~15u;
            };
            return Align(8u * capacity) + Align(0x104) + 0x40 + 0x60u * capacity + 0x60 + sizeof(Mesh);
        }

        /// A bank prepares its replacement while the disc thread owns the allocator.
        /// No resources are taken from the original geometry or permanent physics arenas.
        struct Standby
        {
            GAllocation Pages;               ///< Passed to the title thread at handover.
            std::atomic<bool> Ready = false; ///< Publishes all addresses after successful construction.

            /// @param slot Unit being built on the disc thread.
            void Prepare(const UnitSlot& slot)
            {
                if (Ready.load(std::memory_order_acquire))
                {
                    return;
                }
                auto& memory = *LevelMemory::Instance;
                const auto* system = PhysicsSystem::Get();
                if (!system || slot.Bank >= system->Groups.size() || slot.GeometryArena >= memory.Arenas.size() || memory.Selected.Get() != &memory.Arenas[slot.GeometryArena] || !system->MeshDefinition || system->MeshDefinition->Count != 1)
                {
                    return;
                }
                const auto capacity = system->Groups[slot.Bank].Capacity;
                const auto bytes = GroupBytes(capacity);
                GAllocation storage;
                if (!capacity || !storage.Reserve(*GetRunner().Machine, sizeof(Replacement) + bytes))
                {
                    return;
                }
                const GPointer<Replacement> next(storage.GetAddress());
                for (std::size_t i = 0; i < next->Meshes.size(); ++i)
                {
                    const auto source = system->Meshes[i][slot.Bank];
                    auto& mesh = next->Meshes[i];
                    const auto assembly = GPointer<PhysicsAssembly>::Of(&mesh.Assembly);
                    if (!source || !source->Fixtures || PhysicsAssembly::Construct(assembly, system->MeshDefinition) != assembly || assembly->Fixtures.Get() != &mesh.Fixture)
                    {
                        return;
                    }
                    assembly->Layer = source->Layer;
                    mesh.Fixture.Basis = source->Fixtures->Basis;
                    mesh.Fixture.Position = source->Fixtures->Position;
                }
                auto& arena = next->Arena;
                arena = UnitStorage::Place(*memory.Selected, (next + 1).As<std::byte>(), bytes);
                arena.Alignment = 16;
                {
                    const Selection selection(memory, arena);
                    PhysicsGroup::Construct(GPointer<PhysicsGroup>::Of(&next->Fresh), capacity);
                }
                const auto& group = next->Fresh;
                if (!group.Assembly || !group.Members || !group.Definition || group.Count || group.Capacity != capacity || arena.Top != arena.End)
                {
                    Logger::Warn("streaming: incompatible shared body allocation for bank {}", slot.Bank);
                    return;
                }
                Pages = std::move(storage);
                Ready.store(true, std::memory_order_release);
            }

            /// @param destination New owner on the simulation thread.
            /// @return Whether a complete replacement was available.
            bool Take(GAllocation& destination) noexcept
            {
                if (!Ready.load(std::memory_order_acquire))
                {
                    return false;
                }
                destination = std::move(Pages);
                Ready.store(false, std::memory_order_release);
                return true;
            }
        };

        /// The original arenas and mesh registrations belong to BLACK for the whole session.
        struct Bank
        {
            UnitStorage Original;        ///< Arena descriptors before the first replacement.
            std::uint32_t Geometry = 0;  ///< Geometry arena index.
            std::uint32_t Stage = 0;     ///< Stage arena index.
            GPointer<Replacement> First; ///< First handover holds the game's own registrations.

            /// @param slot Active unit being retired.
            /// @param replacement Stable storage for both registration sets.
            void Remember(const UnitSlot& slot, GPointer<Replacement> replacement) noexcept
            {
                if (First)
                {
                    return;
                }
                auto& memory = *LevelMemory::Instance;
                Geometry = slot.GeometryArena;
                Stage = slot.StageArena;
                Original = { memory.Arenas[Geometry], memory.Arenas[Stage] };
                First = replacement;
            }

            /// @param slot Inactive regular slot being returned to the next mission.
            /// @param system Physics manager with both native banks detached.
            void Restore(UnitSlot& slot, PhysicsSystem& system) const
            {
                auto& arenas = LevelMemory::Instance->Arenas;
                arenas[Geometry] = UnitStorage::Place(Original.Geometry, Original.Geometry.Base, UnitStorage::Size(Original.Geometry));
                arenas[Stage] = UnitStorage::Place(Original.Stage, Original.Stage.Base, UnitStorage::Size(Original.Stage));
                system.Groups[slot.Bank] = First->Previous;
                system.Groups[slot.Bank].Count = 0;
                for (std::size_t i = 0; i < First->PreviousMeshes.size(); ++i)
                {
                    const auto mesh = First->PreviousMeshes[i];
                    system.Meshes[i][slot.Bank] = mesh;
                    slot.Meshes[i].Tree = nullptr;
                    mesh->Fixtures->Shape = GPointer<black::UnitMesh>::Of(&slot.Meshes[i]).As<black::CollisionBox>();
                }
                slot.Sectors = nullptr;
                slot.Compact = nullptr;
                slot.Compound = nullptr;
                slot.CompactCount = 0;
                slot.CompoundCount = 0;
                slot.Volumes = nullptr;
                slot.VolumeCount = 0;
                slot.Triggers = nullptr;
                slot.TriggerCount = 0;
                slot.Lists = {};
            }
        };

        /// Private pages for one transfer. The retirement leaves the old level data untouched.
        struct Transfer
        {
            GAllocation Resources;      ///< Next geometry and stage, held through mission teardown.
            GAllocation Physics;        ///< Replacement and previous assembly pointers.
            UnitStorage Next;           ///< Next arena descriptors, published after the old cache releases.
            UnitDispatch Script;        ///< Optional live stage and delayed actor retirement.
            std::array<float, 4> Start; ///< Original spawn pose, independent of script lifetime.

            /// @param slot Still active bank about to be reused.
            /// @param standby Spare registrations prepared with this bank.
            /// @return Whether all new resources are ready without disturbing the active slot.
            bool Prepare(const UnitSlot& slot, Standby& standby)
            {
                const auto& arenas = LevelMemory::Instance->Arenas;
                if (slot.GeometryArena >= arenas.size() || slot.StageArena >= arenas.size() || slot.GeometryArena == slot.StageArena || !slot.Geometry || !slot.Stage || !slot.Stage->Spawn || (slot.Geometry.As<black::UnitFile>()->SectorCount && !slot.Sectors))
                {
                    return false;
                }
                const auto& geometry = arenas[slot.GeometryArena];
                const auto& stage = arenas[slot.StageArena];
                if (slot.Geometry.GetAddress() != geometry.Base.GetAddress() || slot.Stage.GetAddress() != stage.Base.GetAddress())
                {
                    return false;
                }
                if (!Next.Reserve(Resources, *GetRunner().Machine, geometry, stage) || !standby.Take(Physics))
                {
                    Resources.Reset();
                    return false;
                }
                Start = slot.Stage->Spawn->Placement;
                return true;
            }

            /// Replaces the manager's slots without deregistering the old bodies.
            ///
            /// @param slot Retained description, with its own four mesh shapes.
            /// @param system Physics manager checked before deactivation.
            void Exchange(UnitSlot& slot, PhysicsSystem& system) const noexcept
            {
                const GPointer<Replacement> next(Physics.GetAddress());
                auto& group = system.Groups[slot.Bank];
                next->Previous = group;
                for (std::int32_t i = 0; i < slot.CompoundCount; ++i)
                {
                    auto& owner = slot.Compound[i].Group;
                    if (owner.Get() == &group)
                    {
                        owner = GPointer<PhysicsGroup>::Of(&next->Previous);
                    }
                }
                group = next->Fresh;
                for (std::size_t i = 0; i < slot.Meshes.size(); ++i)
                {
                    auto& mesh = system.Meshes[i][slot.Bank];
                    next->PreviousMeshes[i] = mesh;
                    mesh->Fixtures->Shape = GPointer<black::UnitMesh>::Of(&slot.Meshes[i]).As<black::CollisionBox>();
                    mesh = GPointer<PhysicsAssembly>::Of(&next->Meshes[i].Assembly);
                }
            }

            /// @param slot Released native slot. Both disc requests still use these arena numbers.
            void Publish(const UnitSlot& slot) const
            {
                auto& arenas = LevelMemory::Instance->Arenas;
                const auto resources = GetResources();
                black::Resources::ForgetArena(resources, slot.GeometryArena);
                black::Resources::ForgetArena(resources, slot.StageArena);
                arenas[slot.GeometryArena] = Next.Geometry;
                arenas[slot.StageArena] = Next.Stage;
            }

            /// Repeats the original sector, prop and fixture removal once for this unit.
            ///
            /// @param world Mission being left.
            /// @param slot Earlier unit still present in the world.
            /// @param solver Level solver, still live at the start of World::unload.
            void Remove(GPointer<World> world, UnitSlot& slot, GPointer<PhysicsSolver> solver) const
            {
                for (std::uint32_t i = 0; i < slot.Geometry.As<black::UnitFile>()->SectorCount; ++i)
                {
                    const auto sector = slot.Sectors + i;
                    World::Unlink(world, sector);
                    sector->Methods->Release(sector);
                }
                for (std::int32_t i = 0; i < slot.CompactCount; ++i)
                {
                    black::UnitProp::Detach(GPointer<black::UnitProp>::Of(&slot.Compact[i].Object), world, 1);
                }
                for (std::int32_t i = 0; i < slot.CompoundCount; ++i)
                {
                    black::UnitProp::Detach(GPointer<black::UnitProp>::Of(&slot.Compound[i].Object), world, 1);
                }
                const GPointer<Replacement> next(Physics.GetAddress());
                for (const auto mesh : next->PreviousMeshes)
                {
                    Detach(solver, mesh);
                }
                Detach(solver, next->Previous.Assembly);
                slot.Active = 0;
            }
        };

        /// Detaches links into a script about to leave the scene. Other bindings may still
        /// refer to persistent mission objects.
        ///
        /// @param slot Earlier unit whose script just stopped.
        /// @param stage Storage owned by the retired script.
        void ForgetScript(UnitSlot& slot, const LevelArena& stage) noexcept
        {
            const auto clear = [&stage](black::UnitProp& prop)
            {
                const auto link = prop.Binding.As<std::byte>();
                if (stage.Base <= link && link < stage.End)
                {
                    prop.Binding = nullptr;
                }
            };
            for (std::int32_t i = 0; i < slot.CompactCount; ++i)
            {
                clear(slot.Compact[i].Object);
            }
            for (std::int32_t i = 0; i < slot.CompoundCount; ++i)
            {
                clear(slot.Compound[i].Object);
            }
        }

        /// One mission at a time. The title thread owns the transfer list. Only Standby
        /// interacts with the loader, before the original slot becomes ready.
        struct Residency
        {
            std::array<Standby, 2> Spares;         ///< One producer and one consumer per regular slot.
            std::array<Bank, 2> Banks;             ///< Title allocations to restore at mission exit.
            GPointer<World> Owner;                 ///< Mission with the currently allocated descriptors.
            GPointer<UnitSlot> Retiring;           ///< Non-null only inside the retiring deactivation call.
            GPointer<UnitSlot> Pending;            ///< Arena replacement pending a successful release.
            UnitGeneration Generation;             ///< Geometry load identities for title-side frame capture.
            GAllocation Descriptors;               ///< Stable, consecutive guest slots for the query loops.
            GAllocation Tables;                    ///< Optional script dispatch table per retained unit.
            std::shared_ptr<UnitAmbience> Audio;   ///< Positional sounds in stages leaving their regular slot.
            std::shared_ptr<UnitNavigation> Paths; ///< Earlier movement graphs and their conditional edges.
            std::unique_ptr<Transfer[]> Transfers; ///< Backing storage for handovers, in order.
            std::uint32_t Capacity = 0;            ///< Descriptor count from the mission definition.
            std::uint32_t Count = 0;               ///< Transfers visible to world queries.
            bool Enabled = false;                  ///< Cleared on exit or after an unavailable reservation.
            bool EffectsEnabled = false;           ///< Both placement traversals are available in this release.
            bool ScriptsEnabled = false;           ///< A stage can outlive its original script bank.
            bool ActorsEnabled = false;            ///< Actor references can be resolved in the additional tables.

            /// @return Base of the additional guest descriptors.
            GPointer<UnitSlot> Slots() const noexcept
            {
                return GPointer<UnitSlot>(Descriptors.GetAddress());
            }

            /// @return Parallel object registries when script retention is available.
            GPointer<MissionObjects> Objects() const noexcept
            {
                return GPointer<MissionObjects>(Tables.GetAddress());
            }

            /// @return Parallel load identities in the aligned tail of the same block.
            std::uint64_t* Identities() const noexcept
            {
                static_assert(sizeof(UnitSlot) % alignof(std::uint64_t) == 0);
                return (Slots() + Capacity).As<std::uint64_t>().Get();
            }

            /// @return Paired placement entries after the load identities. Leave room
            ///         for one empty entry when the final pair is incomplete.
            GPointer<UnitEffects> Effects() const noexcept
            {
                return ((Slots() + Capacity).As<std::uint64_t>() + Capacity).As<UnitEffects>();
            }

            /// @param world Loaded mission activating its first slot.
            void Begin(GPointer<World> world)
            {
                if (Owner || !world || !world->Level || !world->Definition || world->Definition->UnitCount <= world->Slots.size())
                {
                    return;
                }
                Owner = world;
                const auto* system = PhysicsSystem::Get();
                const auto wanted = static_cast<std::uint32_t>(world->Definition->UnitCount - world->Slots.size());
                Capacity = system ? std::min(wanted, PhysicsCapacity::GetUnitCapacity(*system)) : 0;
                const auto bytes = Capacity * (sizeof(UnitSlot) + sizeof(std::uint64_t)) + (Capacity + (Capacity & 1u)) * sizeof(UnitEffects);
                if (Capacity && Descriptors.Reserve(*GetRunner().Machine, static_cast<std::uint32_t>(bytes)))
                {
                    Transfers.reset(new (std::nothrow) Transfer[Capacity]{});
                }
                Enabled = Transfers != nullptr;
                if (!Enabled)
                {
                    Descriptors.Reset();
                    Logger::Warn("streaming: cannot reserve {} extra units for level {}", wanted, world->Level);
                }
                else if (ScriptsEnabled && !Tables.Reserve(*GetRunner().Machine, Capacity * sizeof(MissionObjects)))
                {
                    Logger::Warn("streaming: no script tables for level {}, retaining scenery", world->Level);
                }
            }

            /// @param slot Unit entering BLACK's deactivation routine.
            /// @return Whether the scenery can remain in the world at this handover.
            bool Prepare(GPointer<UnitSlot> slot)
            {
                if (!Enabled || Retiring || Pending || Owner != *World::Current || !UnitStorage::Retiring(*Owner, *slot))
                {
                    return false;
                }
                if (Count >= Capacity || !GetResources() || !PhysicsSystem::Get() || !Transfers[Count].Prepare(*slot, Spares[slot->Bank]))
                {
                    Enabled = false;
                    Logger::Warn("streaming: no replacement for level {} unit {}, keeping {} earlier units", Owner->Level, slot->Resident, Count);
                    return false;
                }
                Banks[slot->Bank].Remember(*slot, GPointer<Replacement>(Transfers[Count].Physics.GetAddress()));
                UnitStorage::Keep(*slot, Slots()[Count]);
                Retiring = slot;
                if (Paths)
                {
                    const auto* manager = black::AIManager::Get();
                    if (manager && manager->Selected && manager->Selected->Bank == slot->Bank &&
                        !Paths->Capture(*GetRunner().Machine, *manager, LevelMemory::Instance->Arenas[slot->GeometryArena], Capacity))
                        Logger::Warn("streaming: cannot retain movement graph for unit {}", slot->Resident);
                }
                if (Audio)
                    Audio->Begin(*slot, Owner->Slots[Owner->GetSlot()], Capacity);
                return true;
            }

            /// @param entries Pair that BLACK is searching for the outgoing placements.
            /// @param instances Instances owned by the deactivating geometry.
            /// @return Whether this is a prepared handover in the current scene and
            ///         the instances were moved to the additional traversal.
            bool CaptureEffects(GPointer<UnitEffects> entries, GPointer<const black::PlacedEffect> instances)
            {
                const auto system = *SceneEffects::Current;
                return Retiring && system && entries.Get() == system->Units.data() && UnitStorage::KeepEffects(system->Units, instances, LevelMemory::Instance->Arenas[Retiring->GeometryArena], Effects()[Count]);
            }

            /// @param header Embedded header passed to the native script reset.
            /// @return Whether the entire stage has moved and its reset is now deferred.
            bool CaptureScript(GPointer<void> header)
            {
                if (!Tables || !Retiring || Retiring->GetScript() != header || Slots()[Count].Stage)
                    return false;
                if (Transfers[Count].Script.Take(*Retiring, Slots()[Count], Objects()[Count], ActorsEnabled))
                    return true;
                Logger::Warn("streaming: cannot retain script for level {} unit {}, retaining scenery", Owner->Level, Retiring->Resident);
                return false;
            }

            /// Completes a prepared handover after the regular slot has stopped.
            void Retain()
            {
                if (Audio)
                    Audio->End();
                const auto slot = std::exchange(Retiring, nullptr);
                auto& retained = Slots()[Count];
                if (!retained.Stage)
                {
                    ForgetScript(retained, LevelMemory::Instance->Arenas[slot->StageArena]);
                }
                Transfers[Count].Exchange(retained, *PhysicsSystem::Get());
                Identities()[Count] = Generation.Get(retained.Bank);
                Pending = slot;
                ++Count;
                Logger::Info("streaming: retained level {} unit {} with {} sectors and {} props ({} earlier units)", Owner->Level, retained.Resident, retained.Geometry.As<black::UnitFile>()->SectorCount, retained.CompactCount + retained.CompoundCount, Count);
            }

            /// @param slot Native unit whose resource references just reached zero.
            void Publish(GPointer<UnitSlot> slot)
            {
                if (slot->Bank < Generation.Banks.size())
                {
                    Generation.Banks[slot->Bank] = 0;
                }
                if (Pending == slot)
                {
                    Transfers[Count - 1].Publish(*slot);
                    Pending = nullptr;
                }
            }

            /// Stops further handovers, then unlinks each additional unit while the solver
            /// and the title's mission resources are still available.
            void Remove()
            {
                Enabled = false;
                Pending = nullptr;
                if (Paths)
                    Paths->Stop();
                if (Audio)
                    Audio->Stop();
                while (Count)
                {
                    --Count;
                    auto& earlier = Slots()[Count];
                    auto& transfer = Transfers[Count];
                    if (earlier.Stage)
                    {
                        transfer.Script.Stop(earlier, Objects()[Count]);
                    }
                    const auto effects = Effects();
                    if (const auto instances = effects[Count].Instances)
                    {
                        UnitEffects::Detach(effects + (Count & ~1u), instances);
                    }
                    transfer.Remove(Owner, earlier, PhysicsSystem::Get()->Active);
                    if (earlier.Stage)
                    {
                        transfer.Script.Release();
                        earlier.Stage = nullptr;
                    }
                }
            }

            /// After the regular slots have finished unloading, clear their cache entries
            /// and wait for the last submitted frame before giving back any physical pages.
            void Finish()
            {
                bool waited = false;
                for (std::size_t i = 0; i < Banks.size(); ++i)
                {
                    auto& bank = Banks[i];
                    if (!bank.First)
                    {
                        continue;
                    }
                    const auto resources = GetResources();
                    black::Resources::ForgetArena(resources, bank.Geometry);
                    black::Resources::ForgetArena(resources, bank.Stage);
                    if (!waited)
                    {
                        LevelMemory::Reset(LevelMemory::Instance.GetPointer(), bank.Geometry);
                        waited = true;
                    }
                    bank.Restore(Owner->Slots[i], *PhysicsSystem::Get());
                    bank = {};
                }
                Transfers.reset();
                Tables.Reset();
                Descriptors.Reset();
                Capacity = 0;
                Owner = nullptr;
            }

            /// Clears the public view before the hooks release their storage.
            ~Residency();
        };

        Residency* Current = nullptr; ///< Borrowed while the title hooks are installed.

        Residency::~Residency()
        {
            if (Current == this)
            {
                Current = nullptr;
            }
        }
    }

    void UnitResidency::Install(HookGroup& hooks)
    {
        if (!World::Current || !World::Unlink || !World::Unload || !UnitSlot::Activate || !UnitSlot::Deactivate || !UnitSlot::Release || !UnitSlot::ConstructProps || !PhysicsSystem::Current || !PhysicsGroup::Construct || !PhysicsSolver::Detach || !PhysicsAssembly::Construct || !LevelMemory::Instance || !LevelMemory::Reset || !black::StringTable::Current || !black::Resources::ForgetArena || !black::UnitProp::Detach)
        {
            Logger::Warn("streaming: unit handover functions unavailable, keeping original slots");
            return;
        }
        constexpr std::array Sites = { UnlinkSectors, EndScript, UnlinkProps, RemoveDebris, UnlinkBodies, RemoveSound };
        if (!game::Present(game::CodeSearch(*GetRunner().Machine), "unit handover", Sites) || !InstallQueries(hooks))
        {
            return;
        }
        auto state = std::make_shared<Residency>();
        Current = state.get();
        state->Audio = UnitAmbience::Install(hooks);
        state->Paths = UnitNavigation::Install(hooks);
        state->ScriptsEnabled = UnitDispatch::Install(hooks);
        if (state->ScriptsEnabled)
        {
            hooks.HookFunction(UnitSlot::ResetScript, [state](auto& original, GPointer<void> header)
            {
                return state->CaptureScript(header) || original(header);
            });
            state->ActorsEnabled = UnitDispatch::InstallActors(hooks);
            if (state->ActorsEnabled)
            {
                hooks.HookFunction(black::CharacterPool::ReleaseUnit, [state](auto& original, GPointer<black::CharacterPool> pool, std::int32_t unit)
                {
                    if (!state->Retiring || unit != state->Retiring->Resident || pool.Get() != black::CharacterPool::Get() || !state->Transfers[state->Count].Script.HasActors())
                    {
                        original(pool, unit);
                    }
                });
            }
        }
        state->EffectsEnabled = SceneEffects::Current && UnitEffects::Detach && InstallEffects(hooks);
        if (state->EffectsEnabled)
        {
            hooks.HookFunction(UnitEffects::Detach, [state](auto& original, GPointer<UnitEffects> entries, GPointer<const black::PlacedEffect> instances)
            {
                if (!state->CaptureEffects(entries, instances))
                {
                    original(entries, instances);
                }
            });
        }
        hooks.HookFunction(UnitSlot::ConstructProps, [state](auto& original, GPointer<UnitSlot> slot)
        {
            if (slot->Bank < state->Spares.size())
            {
                state->Spares[slot->Bank].Prepare(*slot);
            }
            original(slot);
        });
        hooks.HookFunction(UnitSlot::Activate, [state](auto& original, GPointer<UnitSlot> slot)
        {
            state->Begin(*World::Current);
            original(slot);
        });
        hooks.HookFunction(UnitSlot::Deactivate, [state](auto& original, GPointer<UnitSlot> slot)
        {
            const bool retain = state->Prepare(slot);
            original(slot);
            if (retain)
            {
                state->Retain();
            }
        });
        hooks.HookFunction(UnitSlot::Release, [state](auto& original, GPointer<UnitSlot> slot)
        {
            const bool released = original(slot);
            if (released)
            {
                state->Publish(slot);
            }
            return released;
        });
        hooks.HookFunction(World::Unload, [state](auto& original, GPointer<World> world)
        {
            if (world == state->Owner && world->UnloadState == 0x1D)
            {
                state->Remove();
            }
            const bool released = original(world);
            if (released && world == state->Owner)
            {
                state->Finish();
            }
            return released;
        });
        const auto preserve = [&hooks](game::CodeSite first, game::CodeSite after)
        {
            hooks.HookInstruction(first.Address, [after](bjit::hook::InstructionContext& context)
            {
                if (Current->Retiring && context.GetRegister(bjit::guest::Register::EBP) == Current->Retiring.GetAddress())
                {
                    context.ContinueAt(after.Address);
                }
            });
        };
        preserve(UnlinkSectors, EndScript);
        preserve(UnlinkProps, RemoveDebris);
        preserve(UnlinkBodies, RemoveSound);
    }

    std::size_t UnitView::GetSize() const noexcept
    {
        return banks.size() + earlier.size();
    }

    const UnitSlot& UnitView::operator[](std::size_t index) const noexcept
    {
        return index < banks.size() ? banks[index] : earlier[index - banks.size()];
    }

    std::uint64_t UnitView::GetGeneration(std::size_t index) const noexcept
    {
        if (index < banks.size())
        {
            return generation[index];
        }
        const auto extra = index - banks.size();
        return extra < retained.size() ? retained[extra] : 0;
    }

    UnitView UnitResidency::Capture(const World& world) noexcept
    {
        UnitView view;
        view.banks = world.Slots;
        if (!Current || World::Get() != &world)
        {
            return view;
        }
        for (std::size_t i = 0; i < world.Slots.size(); ++i)
        {
            const auto& slot = world.Slots[i];
            if (slot.State == UnitSlot::Ready && slot.Geometry)
            {
                view.generation[i] = Current->Generation.Get(i);
            }
        }
        view.earlier = GetRetained(world);
        if (!view.earlier.empty())
        {
            view.retained = { Current->Identities(), view.earlier.size() };
        }
        return view;
    }

    bool UnitResidency::IsEnabled(const World& world) noexcept
    {
        return Current && Current->Owner.Get() == &world && Current->Enabled;
    }

    bool UnitResidency::IsResident(const World& world, int unit) noexcept
    {
        const auto matches = [unit](const UnitSlot& slot)
        {
            return slot.Active && slot.State == UnitSlot::Ready && slot.Resident == unit;
        };
        return unit > 0 && (std::ranges::any_of(world.Slots, matches) || std::ranges::any_of(GetRetained(world), matches));
    }

    const std::array<float, 4>* UnitResidency::GetStart(const World& world, int unit) noexcept
    {
        const auto retained = GetRetained(world);
        for (std::size_t i = 0; i < retained.size(); ++i)
        {
            if (retained[i].Resident == unit)
            {
                return &Current->Transfers[i].Start;
            }
        }
        return nullptr;
    }

    std::span<const UnitSlot> UnitResidency::GetRetained(const World& world) noexcept
    {
        if (!Current || Current->Owner.Get() != &world || !Current->Count)
        {
            return {};
        }
        return { Current->Slots().Get(), Current->Count };
    }

    std::span<const MissionObjects> UnitResidency::GetRetainedObjects(const World& world) noexcept
    {
        if (!Current || Current->Owner.Get() != &world || !Current->Tables || !Current->Count)
        {
            return {};
        }
        return { Current->Objects().Get(), Current->Count };
    }

    std::span<const UnitEffects> UnitResidency::GetRetainedEffects(const World& world) noexcept
    {
        if (!Current || Current->Owner.Get() != &world || !Current->EffectsEnabled || !Current->Count)
        {
            return {};
        }
        return { Current->Effects().Get(), Current->Count };
    }
}
