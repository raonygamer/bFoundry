#include <foundry/script/UnitLoader.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Runner.hpp>
#include <foundry/Runtime.hpp>
#include <foundry/black/Equipment.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>
#include <foundry/script/UnitEvents.hpp>
#include <foundry/script/detail/StageLease.hpp>

#include <algorithm>
#include <array>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>

namespace foundry::script
{
    namespace detail
    {
        using namespace black;

        /// The editor and all its allocations must outlive checkpoint deactivation.
        struct Resident
        {
            /// @param location Unique unit load.
            /// @param machine Machine running this mission.
            /// @param stage Stage file owning the relocated script.
            Resident(Unit location, bjit::guest::Machine& machine, GPointer<StageData> stage) noexcept :
                Location(location),
                Stage(stage),
                Script(machine, *stage->Spawn.As<StageScript>())
            {
            }

            Unit Location;             ///< Stable identity through a checkpoint restart.
            GPointer<StageData> Stage; ///< File identity, including on a cache hit at 0x1EB9C2.
            UnitScript Script;         ///< Owns the relocated additions.
            std::uint32_t Visits = 0;  ///< Number of times BLACK has started this script.
        };
    }

    /// An incoming file can be prepared by the loader while the title plays an adjacent unit.
    namespace
    {
        using namespace black;
        using detail::Resident;

        /// EBX holds the destination slot. StageData has been relocated by 0xB6530 and the first
        /// consumption of the updated record counts is the call to 0x1D77A0 at 0x1DAF5E.
        constexpr game::CodeSite Relocated = { 0x001DAF43, "8B 4B 34 8B 53 1C 8B 43 30 51 8B 4B 18 52 8B 53 10 50 8B 42 04" };

        /// EBP holds the incoming slot. AL selects eviction of the geometry at 0x1EB895.
        /// A geometry miss also evicts its script at 0x1EB8F3. Both files contain resolved
        /// links into one another and must be reconstructed together.
        constexpr game::CodeSite Lookup = { 0x001EB875, "84 C0 74 21 8B 0D ? ? ? ? 66 0F BE B1 EC 5A 00 00 33 D2 8A 75 04 BF 04 00 00" };

        /// Publishes completed changes without holding a lock across the title or a mod callback.
        class UnitLoader
        {
        public:
            /// @param slot Slot whose relocation has just completed.
            void Prepare(GPointer<UnitSlot> slot)
            {
                const auto* world = World::Get();
                if (!world || !slot || slot->StageArena >= stages.size() || slot->Requested < 1 || !slot->Stage || !slot->Stage->Spawn)
                    return;
                std::shared_ptr<Resident> unit;
                std::shared_ptr<Resident> previous;
                {
                    std::scoped_lock lock(mutex);
                    const Unit location = { world->Level, world->Stage, slot->Requested, ++next };
                    unit = std::make_shared<Resident>(location, *GetRunner().Machine, slot->Stage);
                    previous = std::exchange(stages[slot->StageArena], unit);
                }
                Retire(previous);
                Preparing event(unit->Location, *slot, unit->Script);
                GetRuntime().GetEvents().Publish(event);
            }

            /// @param slot Destination of the incoming stage.
            /// @return True if any owner of the cached script now requires different rules.
            bool NeedsReload(GPointer<UnitSlot> slot)
            {
                const auto* world = World::Get();
                if (!world || !slot || slot->Requested < 1)
                    return false;
                std::optional<Reusing> event;
                {
                    std::scoped_lock lock(mutex);
                    for (const auto& stage : stages)
                    {
                        if (stage && stage->Location.Level == world->Level && stage->Location.Stage == world->Stage &&
                            stage->Location.Number == slot->Requested)
                        {
                            event.emplace(stage->Location);
                            break;
                        }
                    }
                }
                if (!event)
                    return false;
                GetRuntime().GetEvents().Publish(*event);
                return event->NeedsReload();
            }

            /// @param slot Slot affected by the completed native transition.
            /// @param state Transition to publish.
            void Notify(GPointer<UnitSlot> slot, Phase state)
            {
                std::optional<UnitChanged> event;
                {
                    std::scoped_lock lock(mutex);
                    if (!slot || !slot->Stage)
                        return;
                    const auto current = std::ranges::find_if(stages, [slot](const auto& resident)
                    {
                        return resident && resident->Stage == slot->Stage;
                    });
                    if (current == stages.end())
                        return;
                    auto& unit = **current;
                    if (state == Phase::Activated)
                        ++unit.Visits;
                    event.emplace(unit.Location, state, unit.Visits);
                }
                GetRuntime().GetEvents().Publish(*event);
            }

            /// Slot release only drops the cache reference at 0x1EB724. BLACK can bind the same
            /// file on a retry without relocating it or rebuilding its lists. Retirement follows
            /// eviction at 0x1F833B, before the allocator reuses that stage's memory.
            ///
            /// @param arena Arena whose resources have been invalidated.
            void Forget(std::uint32_t arena)
            {
                if (arena >= stages.size())
                    return;
                std::shared_ptr<Resident> previous;
                {
                    std::scoped_lock lock(mutex);
                    previous = std::move(stages[arena]);
                }
                Retire(previous);
            }

            /// @param slot Active unit giving back its arena.
            /// @return Its editor and event identity, or null without changing the cache.
            std::shared_ptr<Resident> Detach(const UnitSlot& slot)
            {
                const auto* world = World::Get();
                if (!world || !slot.Active || !slot.Stage || slot.StageArena >= stages.size())
                    return {};
                std::scoped_lock lock(mutex);
                auto& unit = stages[slot.StageArena];
                if (!unit || !unit->Visits || unit->Stage != slot.Stage || unit->Location.Level != world->Level ||
                    unit->Location.Stage != world->Stage || unit->Location.Number != slot.Resident)
                    return {};
                return std::move(unit);
            }

            /// @param unit Evicted script, if this was a stage arena.
            static void Retire(const std::shared_ptr<Resident>& unit)
            {
                if (!unit)
                    return;
                UnitChanged event(unit->Location, Phase::Released, unit->Visits);
                GetRuntime().GetEvents().Publish(event);
            }

        private:
            std::mutex mutex;                                                                               ///< Serializes the two loader paths.
            std::array<std::shared_ptr<Resident>, std::tuple_size_v<decltype(LevelMemory::Arenas)>> stages; ///< One file per stage arena.
            std::uint64_t next = 0;                                                                         ///< Last relocation identifier.
        };

        std::weak_ptr<UnitLoader> Active; ///< The hook group owns the loader through shutdown.
    }

    bool detail::StageLease::Take(const black::UnitSlot& slot)
    {
        const auto loader = Active.lock();
        if (owner || !loader)
            return false;
        owner = loader->Detach(slot);
        return owner != nullptr;
    }

    void detail::StageLease::Release()
    {
        if (const auto unit = std::move(owner))
        {
            UnitChanged event(unit->Location, Phase::Deactivated, unit->Visits);
            GetRuntime().GetEvents().Publish(event);
            UnitLoader::Retire(unit);
        }
    }

    void ObserveUnits(HookGroup& hooks)
    {
        constexpr std::array Sites = { Relocated, Lookup };
        if (!World::Current || !UnitSlot::Activate || !UnitSlot::Deactivate || !Resources::ForgetArena ||
            !game::Present(game::CodeSearch(*GetRunner().Machine), "unit scripts", Sites))
            return;

        const auto loader = std::make_shared<UnitLoader>();
        Active = loader;
        hooks.HookInstruction(Relocated.Address, [loader](bjit::hook::InstructionContext& context)
        {
            loader->Prepare(GPointer<UnitSlot>(context.GetRegister(bjit::guest::Register::EBX)));
        });
        hooks.HookInstruction(Lookup.Address, [loader](bjit::hook::InstructionContext& context)
        {
            using bjit::guest::Register;
            auto& flag = context.GetRegister(Register::EAX);
            if (!(flag & 0xFF) && loader->NeedsReload(GPointer<UnitSlot>(context.GetRegister(Register::EBP))))
                flag |= 1;
        });
        hooks.HookFunction(UnitSlot::Activate, [loader](auto& original, GPointer<UnitSlot> slot)
        {
            const bool active = slot->Active;
            original(slot);
            if (!active && slot->Active)
                loader->Notify(slot, Phase::Activated);
        });
        hooks.HookFunction(UnitSlot::Deactivate, [loader](auto& original, GPointer<UnitSlot> slot)
        {
            const bool active = slot->Active;
            original(slot);
            if (active && !slot->Active)
                loader->Notify(slot, Phase::Deactivated);
        });
        hooks.HookFunction(Resources::ForgetArena, [loader](auto& original, GPointer<Resources> resources, std::uint32_t arena)
        {
            original(resources, arena);
            loader->Forget(arena);
        });
    }
}
