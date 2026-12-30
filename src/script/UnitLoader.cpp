#include <foundry/script/UnitLoader.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Runner.hpp>
#include <foundry/Runtime.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>
#include <foundry/script/UnitEvents.hpp>

#include <map>
#include <memory>
#include <mutex>
#include <optional>

namespace foundry::script
{
    /// An incoming file can be prepared by the loader while the title plays an adjacent unit.
    namespace
    {
        using namespace black;

        /// EBX holds the destination slot. StageData has been relocated by 0xB6530 and the first
        /// consumption of the updated record counts is the call to 0x1D77A0 at 0x1DAF5E.
        constexpr game::CodeSite Relocated = { 0x001DAF43, "8B 4B 34 8B 53 1C 8B 43 30 51 8B 4B 18 52 8B 53 10 50 8B 42 04" };

        /// The editor and all its allocations must outlive checkpoint deactivation.
        struct Resident
        {
            /// @param location Unique unit load.
            /// @param machine Machine running this mission.
            /// @param header Relocated script awaiting list allocation.
            Resident(Unit location, bjit::guest::Machine& machine, StageScript& header) noexcept :
                Location(location),
                Script(machine, header)
            {
            }

            Unit Location;            ///< Stable identity through a checkpoint restart.
            UnitScript Script;        ///< Owns the relocated additions.
            std::uint32_t Visits = 0; ///< Number of times BLACK has started this script.
        };

        /// Publishes completed changes without holding a lock across the title or a mod callback.
        class UnitLoader
        {
        public:
            /// @param slot Slot whose relocation has just completed.
            void Prepare(GPointer<UnitSlot> slot)
            {
                const auto* world = World::Get();
                if (!world || !slot || slot->Requested < 1 || !slot->Stage || !slot->Stage->Spawn)
                    return;
                std::shared_ptr<Resident> unit;
                {
                    std::scoped_lock lock(mutex);
                    const Unit location = { world->Level, world->Stage, slot->Requested, ++next };
                    unit = std::make_shared<Resident>(location, *GetRunner().Machine, *slot->Stage->Spawn.As<StageScript>());
                    stages.insert_or_assign(slot, unit);
                }
                Preparing event(unit->Location, *slot, unit->Script);
                GetRuntime().GetEvents().Publish(event);
            }

            /// @param slot Slot affected by the completed native transition.
            /// @param state Transition to publish.
            void Notify(GPointer<UnitSlot> slot, Phase state)
            {
                std::optional<UnitChanged> event;
                {
                    std::scoped_lock lock(mutex);
                    const auto current = stages.find(slot);
                    if (current == stages.end())
                        return;
                    auto& unit = *current->second;
                    if (state == Phase::Activated)
                        ++unit.Visits;
                    event.emplace(unit.Location, state, unit.Visits);
                    if (state == Phase::Released)
                        stages.erase(current);
                }
                GetRuntime().GetEvents().Publish(*event);
            }

        private:
            std::mutex mutex;                                               ///< Serializes the two loader paths.
            std::map<GPointer<UnitSlot>, std::shared_ptr<Resident>> stages; ///< Editors owned until native release.
            std::uint64_t next = 0;                                         ///< Last relocation identifier.
        };
    }

    void ObserveUnits(HookGroup& hooks)
    {
        if (!World::Current || !UnitSlot::Activate || !UnitSlot::Deactivate || !UnitSlot::Release ||
            !game::Present(game::CodeSearch(*GetRunner().Machine), "unit scripts", std::span(&Relocated, 1)))
            return;

        const auto loader = std::make_shared<UnitLoader>();
        hooks.HookInstruction(Relocated.Address, [loader](bjit::hook::InstructionContext& context)
        {
            loader->Prepare(GPointer<UnitSlot>(context.GetRegister(bjit::guest::Register::EBX)));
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
        hooks.HookFunction(UnitSlot::Release, [loader](auto& original, GPointer<UnitSlot> slot)
        {
            const bool done = original(slot);
            if (done && !slot->Stage)
                loader->Notify(slot, Phase::Released);
            return done;
        });
    }
}
