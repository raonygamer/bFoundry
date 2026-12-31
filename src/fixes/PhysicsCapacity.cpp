#include <foundry/fixes/PhysicsCapacity.hpp>

#include <foundry/GAllocation.hpp>
#include <foundry/HookGroup.hpp>
#include <foundry/Logger.hpp>
#include <foundry/Runner.hpp>
#include <foundry/fixes/detail/PhysicsPool.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <memory>

namespace foundry::fixes
{
    namespace
    {
        using bjit::guest::Register;
        using bjit::hook::InstructionContext;
        using black::CharacterCollider;
        using black::PhysicsLimits;
        using black::PhysicsSolver;
        using black::PhysicsSystem;
        using black::PropCollider;
        /// One additional character collider and its slot metadata.
        using CharacterSlot = PhysicsPool<CharacterCollider>::Slot;
        /// One additional prop collider and its slot metadata.
        using PropSlot = PhysicsPool<PropCollider>::Slot;

        /// Scratch used only while calling the two size queries and constructors.
        struct Construction
        {
            PhysicsLimits Limits;       ///< Copied and adjusted before either size query.
            black::PhysicsSize Solver;  ///< Body pool and registration tables.
            black::PhysicsSize Pairs;   ///< Candidate pairs and contacts.
            black::PhysicsBuffer Input; ///< Aligned location for the next constructor.
        };

        /// @param solver Active solver.
        /// @return Whether all storage held by registrations has been returned.
        bool Empty(const PhysicsSolver& solver) noexcept
        {
            return !solver.AssemblyCount && !solver.FixtureCount && solver.World && !solver.World->BodyCount && !solver.World->JointCount && solver.World->FreeBodies == solver.World->BodyCapacity;
        }

        /// @param system Physics manager in use.
        /// @return Whether an individual registration fits each solver table.
        bool HasRoom(const PhysicsSystem& system) noexcept
        {
            const auto solver = system.Active;
            return solver && solver->World && solver->World->FreeBodies && solver->AssemblyCount < solver->AssemblyCapacity && solver->FixtureCount < solver->FixtureCapacity;
        }

        /// Preserves the original step, response and exclusion settings from 0xDF881–0xDF92D.
        ///
        /// @param source Empty solver being replaced.
        /// @param target Fresh, empty solver with its own lists and scratch.
        void CopySettings(const PhysicsSolver& source, PhysicsSolver& target) noexcept
        {
            target.Flags = source.Flags;
            target.Layers = source.Layers;
            auto& world = *target.World;
            const auto& original = *source.World;
            world.PostFlags = original.PostFlags;
            world.Gravity = original.Gravity;
            world.GravityStep = original.GravityStep;
            world.Step = original.Step;
            world.Rate = original.Rate;
            world.ContactMargin = original.ContactMargin;
            world.RestSteps = original.RestSteps;
            world.RestLimit = original.RestLimit;
            world.Iterations = original.Iterations;
        }

        /// @param bytes Size returned by one of the title queries.
        /// @return Offset of the next buffer on the alignment required by both constructors.
        constexpr std::uint64_t Aligned(std::uint32_t bytes) noexcept
        {
            return (std::uint64_t(bytes) + 127) & ~std::uint64_t(127);
        }

        /// One allocation for the solver, both overflow pools and owners of additional bodies.
        /// The original solver belongs to the game's permanent arena and needs no release here.
        struct Storage
        {
            GAllocation Pages;                         ///< Live guest pointers stay fixed for the entire mission.
            GPointer<PhysicsSolver> Solver;            ///< The solver backed by Pages.
            PhysicsBudget Capacity;                    ///< Current pool sizes.
            PhysicsBudget Requested;                   ///< Minimums requested by mods or observed under load.
            PhysicsPool<CharacterCollider> Characters; ///< Characters beyond the inline records.
            PhysicsPool<PropCollider> Props;           ///< Dynamic props beyond the inline records.
            std::span<GPointer<void>> Owners;          ///< Extension of the original body owner table.

            /// @param system Physics manager in use.
            /// @return Whether this allocation provides the manager's current solver.
            bool Owns(const PhysicsSystem& system) const noexcept
            {
                return Solver && system.Active == Solver;
            }

            /// Mirrors 0xDF6F7–0xDF857 with fresh storage for both constructors. Publish
            /// nothing until the new world and both free lists have been checked.
            ///
            /// @param system Manager with no live registrations.
            /// @param budget Pool sizes validated against the broad phase's index format.
            /// @return True if the required capacity is now available.
            bool Prepare(PhysicsSystem& system, PhysicsBudget budget)
            {
                if (Owns(system) && Capacity.Covers(budget))
                {
                    return true;
                }
                const auto& original = *PhysicsLimits::Defaults;
                if (budget.Total() > PhysicsBudget::Maximum || original.Assemblies != PhysicsBudget::Bodies || original.Fixtures != original.Assemblies || original.Bodies != original.Assemblies)
                {
                    return false;
                }
                auto& machine = *GetRunner().Machine;
                GAllocation scratch;
                if (!scratch.Reserve(machine, sizeof(Construction)))
                {
                    return false;
                }
                const GPointer<Construction> layout(scratch.GetAddress());
                auto& limits = layout->Limits;
                limits = original;
                const auto count = static_cast<std::uint32_t>(budget.Total());
                limits.Assemblies = count;
                limits.Fixtures = count;
                limits.Bodies = count;
                // Keep the title's allowance of potential pairs and contacts per body.
                // Ragdoll joint counts are independent of single-body registrations.
                limits.Pairs = original.Pairs * count / original.Bodies;
                limits.Contacts = original.Contacts * count / original.Bodies;
                const auto settings = GPointer<PhysicsLimits>::Of(&limits);
                const auto first = GPointer<black::PhysicsSize>::Of(&layout->Solver);
                const auto second = GPointer<black::PhysicsSize>::Of(&layout->Pairs);
                if (PhysicsSolver::MeasureSolver(first, settings) != first || PhysicsSolver::MeasurePairs(second, settings) != second || first->Alignment != 128 || second->Alignment != 128 || !first->Bytes || !second->Bytes)
                {
                    return false;
                }
                const auto pairOffset = Aligned(first->Bytes);
                const auto characterOffset = pairOffset + Aligned(second->Bytes);
                const auto propOffset = characterOffset + budget.ExtraCharacters * sizeof(CharacterSlot);
                const auto ownerOffset = propOffset + budget.ExtraProps * sizeof(PropSlot);
                const auto bytes = ownerOffset + (count - PhysicsBudget::Bodies) * sizeof(GPointer<void>);
                GAllocation next;
                if (bytes > std::numeric_limits<std::uint32_t>::max() || !next.Reserve(machine, static_cast<std::uint32_t>(bytes)))
                {
                    return false;
                }

                const GPointer<std::byte> base(next.GetAddress());
                const auto input = GPointer<black::PhysicsBuffer>::Of(&layout->Input);
                *input = { base, 0 };
                const auto solver = PhysicsSolver::Construct(input, settings);
                *input = { base + pairOffset, 0 };
                const auto pairs = PhysicsSolver::ConstructPairs(input, settings);
                if (solver != base.As<PhysicsSolver>() || pairs != input->Data || !Empty(*solver) || solver->AssemblyCapacity != count || solver->FixtureCapacity != count || solver->World->BodyCapacity != count)
                {
                    return false;
                }
                PhysicsSolver::BindPairs(solver, pairs);
                if (!solver->Pairs || !solver->World->Contacts || solver->World->ContactCapacity != limits.Contacts)
                {
                    return false;
                }
                CopySettings(*system.Active, *solver);
                Characters.Reset({ (base + characterOffset).As<CharacterSlot>().Get(), budget.ExtraCharacters });
                Props.Reset({ (base + propOffset).As<PropSlot>().Get(), budget.ExtraProps });
                Owners = { (base + ownerOffset).As<GPointer<void>>().Get(), count - PhysicsBudget::Bodies };
                Capacity = budget;
                Solver = solver;
                system.Active = solver;
                Pages = std::move(next);
                Logger::Info("physics: {} bodies for {} characters, {} props and {} extra units ({} bytes)", count, PhysicsBudget::Characters + budget.ExtraCharacters, PhysicsBudget::Props + budget.ExtraProps, budget.Retained, bytes);
                return true;
            }

            /// @param system Manager being reset at mission entry.
            void Begin(PhysicsSystem& system)
            {
                const auto* world = black::World::Get();
                const std::uint8_t count = world && world->Definition ? world->Definition->UnitCount : 1;
                auto desired = PhysicsBudget::Campaign(count);
                const bool fits = desired.Include(Requested);
                if (!system.Active || !Empty(*system.Active) || Characters.GetEnd() || Props.GetEnd())
                {
                    // A surviving assembly still owns its body numbers and owner entries.
                    if (!fits || !Owns(system) || !Capacity.Covers(desired))
                    {
                        Logger::Warn("physics: live registrations prevent solver growth");
                    }
                    return;
                }
                if (!fits || !Prepare(system, desired))
                {
                    Logger::Warn("physics: requested capacity unavailable, trying mission requirements");
                    const auto mission = PhysicsBudget::Mission(count);
                    auto minimum = mission;
                    if ((!minimum.Include(Requested) || !Prepare(system, minimum)) && !Prepare(system, mission) && !Prepare(system, { 0, 0, mission.Retained }))
                    {
                        Logger::Warn("physics: keeping existing solver and capacities");
                    }
                }
                std::ranges::fill(Owners, nullptr);
            }

            /// @param characters True for a character pool request, false for props.
            /// @note Current addresses remain valid. Only the next empty solver may grow.
            void Saturated(bool characters) noexcept
            {
                const auto count = characters ? PhysicsBudget::Characters + Capacity.ExtraCharacters : PhysicsBudget::Props + Capacity.ExtraProps;
                const auto room = PhysicsBudget::Maximum - static_cast<std::uint32_t>(Capacity.Total());
                const auto next = count + std::min(count, room);
                Requested.Request(characters ? next : 0, characters ? 0 : next);
            }

            /// @param index Active body number.
            /// @return Owner entry in the extension, or null outside the allocated range.
            GPointer<void>* ExtraOwner(std::uint32_t index) const noexcept
            {
                const auto extra = index - PhysicsBudget::Bodies;
                return extra < Owners.size() ? &Owners[extra] : nullptr;
            }

            /// Removes an overflow collider in the order used at 0xDBB8D and 0xDBC0D.
            ///
            /// @param assembly Single-fixture solver registration.
            void Unlink(GPointer<black::PhysicsAssembly> assembly)
            {
                const auto index = assembly->Fixtures->Body->ID;
                if (index < PhysicsBudget::Bodies)
                {
                    (*PhysicsSystem::BodyOwners)[index] = nullptr;
                }
                else if (auto* entry = ExtraOwner(index))
                {
                    *entry = nullptr;
                }
                PhysicsSolver::Detach(Solver, assembly);
            }

            /// @param cursor Loop index immediately after the inline prop records.
            /// @return Next active additional collider, or null after the last one.
            GPointer<void> Next(std::uint32_t& cursor) const noexcept
            {
                auto index = cursor - PhysicsBudget::Props;
                for (; index < Props.GetEnd(); ++index)
                {
                    if (const auto prop = Props.Get(index))
                    {
                        cursor = index + PhysicsBudget::Props;
                        return prop;
                    }
                }
                for (index = std::max(index, Capacity.ExtraProps) - Capacity.ExtraProps; index < Characters.GetEnd(); ++index)
                {
                    if (const auto character = Characters.Get(index))
                    {
                        cursor = index + Capacity.ExtraProps + PhysicsBudget::Props;
                        return character;
                    }
                }
                return {};
            }

            /// Releases the public view before the hook group gives back the pages.
            ~Storage();
        };

        Storage* Current = nullptr; ///< Borrowed on the title thread while the mission hook exists.

        Storage::~Storage()
        {
            if (Current == this)
            {
                Current = nullptr;
            }
        }

        /// All absolute accesses to the title's 166 entries at 0x2ED418. Leave each instruction
        /// intact for its own range so other consumers still see the original table.
        constexpr game::CodeSite LookupOwner = { 0x000DBA8D, "8B 04 8D ? ? ? ? 5E C3" };
        /// Collision processing looks up each body owner by its ID in EAX.
        constexpr std::array ReadOwners = {
            game::CodeSite{ 0x000E0CCB, "8B 0C 85 ? ? ? ? 89 4C 24 20 8B 0B" },
            game::CodeSite{ 0x000E0CF4, "8B 0C 85 ? ? ? ? 8B 56 60 8A 82 8C 00 00 00" },
        };
        /// Registration sites storing the owning collider from ESI by body ID.
        constexpr std::array WriteOwners = {
            game::CodeSite{ 0x000DBAF2, "89 34 85 ? ? ? ? 5B C2 04 00" },
            game::CodeSite{ 0x000DBB52, "89 34 85 ? ? ? ? 5B C2 04 00" },
            game::CodeSite{ 0x000DBBB3, "89 34 85 ? ? ? ? 8B 4D 34 51 8B 0B" },
            game::CodeSite{ 0x000DBC33, "89 34 85 ? ? ? ? 8B 4D 34 51 8B 0B" },
            game::CodeSite{ 0x000DF482, "89 34 85 ? ? ? ? 5F B0 01 5E 8B E5 5D C2 04 00" },
            game::CodeSite{ 0x000E090C, "89 34 85 ? ? ? ? 5F 5E C7 83 04 8B 00 00" },
        };
        /// The two detachment sites clear a body's absolute owner entry.
        constexpr std::array ClearOwners = {
            game::CodeSite{ 0x000DC402, "C7 04 85 ? ? ? ? 00 00 00 00 8B 44 24 14" },
            game::CodeSite{ 0x000DC460, "C7 04 85 ? ? ? ? 00 00 00 00 5B 59 C2 04 00" },
        };

        /// Exhaustion of the inline character table normally passes a null ESI to 0xDF120.
        constexpr game::CodeSite CharacterFull = { 0x000DF421, "33 F6 8B 7D 08 E8 ? ? ? ? 8B 4E 34" };
        /// Constructs a character registration in the selected ESI record.
        constexpr game::CodeSite CharacterReady = { 0x000DF423, "8B 7D 08 E8 ? ? ? ? 8B 4E 34 6A 04 C6 46 3C" };
        /// Restores the caller's registers after the registration attempt.
        constexpr game::CodeSite CharacterExit = { 0x000DF489, "5F B0 01 5E 8B E5 5D C2 04 00" };
        /// Success result overridden on exhaustion of both collider pools.
        constexpr game::CodeSite CharacterResult = { 0x000DF48A, "B0 01 5E 8B E5 5D C2 04 00" };

        /// The selector serves both the availability checks and the registration call.
        /// Its second loop would pick an occupied slot and destroy the earlier prop.
        constexpr game::CodeSite PropsFull = { 0x000DC2C2, "56 57 33 FF 8D B1 88 00 00 00 8D 64 24 00" };
        /// Return the selected index in EAX without displacing a live collider.
        constexpr game::CodeSite PropIndex = { 0x000DC303, "5D 5B C3 CC CC CC CC CC CC CC CC CC CC" };
        /// Inline occupancy check while claiming a free prop record.
        constexpr game::CodeSite ClaimProp = { 0x000E07FA, "8A 84 3E B0 22 00 00 84 C0 74 08 57 8B C6" };
        /// Return the selected prop collider in EAX.
        constexpr game::CodeSite ReturnProp = { 0x000E081E, "5E C3 55 8B EC 83 E4 F0 51 53 8B 5D 08 56" };
        /// Inline occupancy check while constructing a prop registration.
        constexpr game::CodeSite RegisterProp = { 0x000E0845, "8A 84 1E B0 22 00 00 84 C0 74 08 53 8B C6" };
        /// Failure return for a prop that cannot fit in the solver.
        constexpr game::CodeSite PropRejected = { 0x000E086B, "32 C0 5F 5E 5B 8B E5 5D C2 0C 00" };
        /// Initialize the prop collider selected in ESI.
        constexpr game::CodeSite PropReady = { 0x000E0876, "E8 ? ? ? ? C6 46 3C 01 8A 87 3A 01 00" };

        /// Enter the same transform and result passes for the extra live colliders.
        /// The following character loops remain available to mods with their own registrations.
        constexpr game::CodeSite BeforeStep = { 0x000E0B4B, "33 FF 8D B3 54 23 00 00 8A 84 3B 60 29 00 00" };
        /// Copy a live prop's transform into its assembly before solving.
        constexpr game::CodeSite Transform = { 0x000E0ACB, "8B 46 FC 0F 28 40 70 0F 28 88 80 00 00 00" };
        /// Start the character pass after applying the prop results.
        constexpr game::CodeSite AfterStep = { 0x000E0C30, "33 F6 8D BB 20 23 00 00 EB 06 8D 9B 00 00 00 00" };
        /// Apply the solver result to the prop collider in EDI.
        constexpr game::CodeSite Apply = { 0x000E0C20, "8B C7 E8 ? ? ? ? 46 83 C7 50 83 FE 6E 7C E5" };

        /// @param hooks Group owning all accesses to the parallel owner table.
        void InstallOwners(HookGroup& hooks)
        {
            const auto read = [](InstructionContext& context, Register source, Register target)
            {
                const auto index = context.GetRegister(source);
                if (index >= PhysicsBudget::Bodies)
                {
                    const auto* owner = Current->ExtraOwner(index);
                    context.GetRegister(target) = owner ? owner->GetAddress() : 0;
                    context.Skip();
                }
            };
            const auto write = [](InstructionContext& context, GPointer<void> owner)
            {
                const auto index = context.GetRegister(Register::EAX);
                if (index >= PhysicsBudget::Bodies)
                {
                    if (auto* entry = Current->ExtraOwner(index))
                    {
                        *entry = owner;
                    }
                    context.Skip();
                }
            };
            hooks.HookInstruction(LookupOwner.Address, [read](InstructionContext& context)
            {
                read(context, Register::ECX, Register::EAX);
            });
            for (const auto& site : ReadOwners)
            {
                hooks.HookInstruction(site.Address, [read](InstructionContext& context)
                {
                    read(context, Register::EAX, Register::ECX);
                });
            }
            for (const auto& site : WriteOwners)
            {
                hooks.HookInstruction(site.Address, [write](InstructionContext& context)
                {
                    write(context, GPointer<void>(context.GetRegister(Register::ESI)));
                });
            }
            for (const auto& site : ClearOwners)
            {
                hooks.HookInstruction(site.Address, [write](InstructionContext& context)
                {
                    write(context, nullptr);
                });
            }
        }

        /// @param hooks Group owning the character allocation and removal paths.
        void InstallCharacters(HookGroup& hooks)
        {
            hooks.HookInstruction(CharacterFull.Address, [](InstructionContext& context)
            {
                const GPointer<PhysicsSystem> system(context.GetRegister(Register::EBX));
                const auto collider = Current->Owns(*system) && HasRoom(*system) ? Current->Characters.Acquire() : nullptr;
                if (!collider)
                {
                    Current->Saturated(true);
                }
                context.GetRegister(Register::ESI) = collider.GetAddress();
                context.ContinueAt(collider ? CharacterReady.Address : CharacterExit.Address);
            });
            hooks.HookInstruction(CharacterResult.Address, [](InstructionContext& context)
            {
                if (!context.GetRegister(Register::ESI))
                {
                    context.GetRegister(Register::EAX) = 0;
                    context.Skip();
                }
            });
            hooks.HookFunction(PhysicsSystem::RemoveCharacter, [](auto& original, GPointer<PhysicsSystem> system, GPointer<CharacterCollider> collider)
            {
                if (!Current->Owns(*system) || !Current->Characters.Contains(collider))
                {
                    return original(system, collider);
                }
                if (collider->Owner)
                {
                    Current->Unlink(collider->Assembly);
                    collider->Owner->Collider = nullptr;
                    Current->Characters.Release(collider);
                }
            });
        }

        /// @param hooks Group owning joint prop availability checks, registration and removal.
        void InstallProps(HookGroup& hooks)
        {
            hooks.HookInstruction(PropsFull.Address, [](InstructionContext& context)
            {
                const GPointer<PhysicsSystem> system(context.GetRegister(Register::ECX));
                if (Current->Owns(*system))
                {
                    auto& result = context.GetRegister(Register::EAX);
                    if (Current->Props.Available() && HasRoom(*system))
                    {
                        result = PhysicsBudget::Props + Current->Props.Find();
                    }
                    else
                    {
                        result = std::numeric_limits<std::uint32_t>::max();
                        Current->Saturated(false);
                    }
                    context.ContinueAt(PropIndex.Address);
                }
            });
            // The index is a hint. Several callers save it before creating the object.
            // Recheck the free list here in case another registration used that slot.
            const auto claim = [](InstructionContext& context, Register manager)
            {
                const GPointer<PhysicsSystem> system(context.GetRegister(manager));
                if (!Current->Owns(*system))
                {
                    return;
                }
                const auto index = context.GetRegister(Register::ESI);
                const bool room = HasRoom(*system);
                if (room && index < PhysicsBudget::Props && !system->PropUsed[index])
                {
                    return;
                }
                const auto collider = room ? Current->Props.Acquire() : nullptr;
                if (!collider)
                {
                    Current->Saturated(false);
                }
                if (manager == Register::EBX)
                {
                    context.GetRegister(Register::ESI) = collider.GetAddress();
                    context.ContinueAt(collider ? PropReady.Address : PropRejected.Address);
                }
                else
                {
                    context.GetRegister(Register::EAX) = collider.GetAddress();
                    context.ContinueAt(ReturnProp.Address);
                }
            };
            hooks.HookInstruction(ClaimProp.Address, [claim](InstructionContext& context)
            {
                claim(context, Register::EDI);
            });
            hooks.HookInstruction(RegisterProp.Address, [claim](InstructionContext& context)
            {
                claim(context, Register::EBX);
            });
            hooks.HookFunction(PhysicsSystem::RemoveProp, [](auto& original, GPointer<PhysicsSystem> system, GPointer<PropCollider> collider)
            {
                if (!Current->Owns(*system) || !Current->Props.Contains(collider))
                {
                    return original(system, collider);
                }
                if (collider->Owner)
                {
                    Current->Unlink(collider->Assembly);
                    collider->Owner->Physics = nullptr;
                    Current->Props.Release(collider);
                }
            });
        }
    }

    void PhysicsCapacity::Install(HookGroup& hooks)
    {
        if (!PhysicsLimits::Defaults || !PhysicsSolver::MeasureSolver || !PhysicsSolver::MeasurePairs || !PhysicsSolver::Construct || !PhysicsSolver::ConstructPairs || !PhysicsSolver::BindPairs || !PhysicsSolver::Detach || !PhysicsSystem::BeginMission || !PhysicsSystem::BodyOwners || !PhysicsSystem::RemoveCharacter || !PhysicsSystem::RemoveProp || !black::World::Current)
        {
            Logger::Warn("physics: solver constructors or owner tables unavailable, keeping original pools");
            return;
        }
        constexpr std::array Sites = { LookupOwner, CharacterFull, CharacterReady, CharacterExit, CharacterResult, PropsFull, PropIndex, ClaimProp, ReturnProp, RegisterProp, PropRejected, PropReady, BeforeStep, Transform, AfterStep, Apply };
        const game::CodeSearch code(*GetRunner().Machine);
        if (!game::Present(code, "physics capacity", Sites) || !game::Present(code, "physics owner reads", ReadOwners) || !game::Present(code, "physics owner writes", WriteOwners) || !game::Present(code, "physics owner resets", ClearOwners))
        {
            return;
        }
        auto storage = std::make_shared<Storage>();
        Current = storage.get();
        hooks.HookFunction(PhysicsSystem::BeginMission, [storage](auto& original, GPointer<PhysicsSystem> system)
        {
            storage->Begin(*system);
            return original(system);
        });
        InstallOwners(hooks);
        InstallCharacters(hooks);
        InstallProps(hooks);
        hooks.HookInstruction(BeforeStep.Address, [](InstructionContext& context)
        {
            if (const auto record = Current->Next(context.GetRegister(Register::EDI)))
            {
                context.GetRegister(Register::ESI) = record.GetAddress() + offsetof(PropCollider, Assembly);
                context.ContinueAt(Transform.Address);
            }
        });
        hooks.HookInstruction(AfterStep.Address, [](InstructionContext& context)
        {
            if (const auto record = Current->Next(context.GetRegister(Register::ESI)))
            {
                context.GetRegister(Register::EDI) = record.GetAddress();
                context.ContinueAt(Apply.Address);
            }
        });
    }

    bool PhysicsCapacity::Request(std::uint32_t characters, std::uint32_t props) noexcept
    {
        return Current && Current->Requested.Request(characters, props);
    }

    std::uint32_t PhysicsCapacity::GetCharacterCapacity(const PhysicsSystem& system) noexcept
    {
        return PhysicsBudget::Characters + (Current && Current->Owns(system) ? Current->Capacity.ExtraCharacters : 0);
    }

    std::uint32_t PhysicsCapacity::GetPropCapacity(const PhysicsSystem& system) noexcept
    {
        return PhysicsBudget::Props + (Current && Current->Owns(system) ? Current->Capacity.ExtraProps : 0);
    }

    bool PhysicsCapacity::CanRegisterCharacter(const PhysicsSystem& system) noexcept
    {
        return HasRoom(system) && (std::ranges::contains(system.Used, 0) || (Current && Current->Owns(system) && Current->Characters.Available()));
    }

    bool PhysicsCapacity::CanRegisterProp(const PhysicsSystem& system) noexcept
    {
        return HasRoom(system) && (std::ranges::contains(system.PropUsed, 0) || (Current && Current->Owns(system) && Current->Props.Available()));
    }

    std::uint32_t PhysicsCapacity::GetUnitCapacity(const PhysicsSystem& system) noexcept
    {
        return Current && Current->Owns(system) ? Current->Capacity.Retained : 0;
    }
}
