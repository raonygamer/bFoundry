#include <foundry/fixes/detail/UnitDispatch.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Runner.hpp>
#include <foundry/black/AreaTrigger.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/fixes/UnitResidency.hpp>
#include <foundry/fixes/detail/UnitStorage.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <algorithm>
#include <limits>
#include <utility>

namespace foundry::fixes::detail
{
    namespace
    {
        using bjit::guest::Register;
        using black::AreaTrigger;
        using black::Character;
        using black::CharacterPool;
        using black::MissionObjects;
        using black::UnitAction;
        using black::UnitSlot;
        using black::World;

        /// The script reset reads the global mission table twice. ESI stays on the
        /// unit's inline header while each virtual reset runs. Only the unit being
        /// stopped redirects the reads, so the two live lists are never borrowed.
        constexpr game::CodeSite FirstTable = { 0x001B50DA, "A1 ? ? ? ? 8B 4E 24 3B 48 78 75 09 89 58 78 66" };
        /// EAX holds the destination of the spawn list unlink.
        constexpr game::CodeSite FirstUnlink = { 0x001B50DF, "8B 4E 24 3B 48 78 75 09 89 58 78 66 89 58 18" };
        /// The title refreshes the table after each action reset.
        constexpr game::CodeSite NextTable = { 0x001B5192, "A1 ? ? ? ? 33 D2 47 3B FD 7C E8 8B 4E 20 3B 48 70" };
        /// EAX holds the destination of the remaining list unlinks.
        constexpr game::CodeSite NextUnlink = { 0x001B5197, "33 D2 47 3B FD 7C E8 8B 4E 20 3B 48 70 75 09" };
        /// The brain's two-bank search continues here. The other caller at
        /// 0x1C2016 is an action searching only the orders in its own unit.
        constexpr game::CodeSite BrainOrder = { 0x00193939, "8B F8 85 FF 75 06 43 83 FB 02 7C CB 5B 8B 74 24 10" };

        /// Redirects the title's two registry reads for this reset only.
        class Reset
        {
        public:
            /// @param slot Earlier slot being retired.
            /// @param table Corresponding object registry.
            Reset(UnitSlot& slot, MissionObjects& table) noexcept :
                header(slot.GetScript()),
                destination(GPointer<MissionObjects>::Of(&table)),
                previous(std::exchange(Current, this))
            {
            }

            /// Restores the outer context on normal return and on title termination.
            ~Reset()
            {
                Current = previous;
            }

            /// The reset stays on the calling thread.
            Reset(const Reset&) = delete;
            /// Nested calls have their own context.
            Reset& operator=(const Reset&) = delete;

            /// @param hooks Lifetime of the instruction redirect.
            /// @param load Read of MissionObjects::Current.
            /// @param resume Instruction consuming the resulting EAX.
            static void Install(HookGroup& hooks, game::CodeSite load, game::CodeSite resume)
            {
                hooks.HookInstruction(load.Address, [resume](bjit::hook::InstructionContext& context)
                {
                    if (Current && Current->header.GetAddress() == context.GetRegister(Register::ESI))
                    {
                        context.GetRegister(Register::EAX) = Current->destination.GetAddress();
                        context.ContinueAt(resume.Address);
                    }
                });
            }

        private:
            static inline thread_local Reset* Current = nullptr; ///< Set only inside this final reset.
            GPointer<void> header;                               ///< Header passed to the native reset.
            GPointer<MissionObjects> destination;                ///< Private table being unlinked.
            Reset* previous;                                     ///< Enclosing reset, if any.
        };

        /// @param table Live lists of this stage.
        /// @param oldHeader Header being returned to the loader.
        /// @param newHeader Header that will stay with the script.
        /// @note The five owners all belong to the action lists at +0x68 and +0x6C.
        ///       Other actions at the same positions have unrelated layouts.
        void Rebind(const MissionObjects& table, GPointer<void> oldHeader, GPointer<void> newHeader)
        {
            constexpr std::size_t Actions = 3;
            const std::array types = {
                UnitAction::Type27.GetPointer(), UnitAction::Type39.GetPointer(), UnitAction::Type40.GetPointer(),
                UnitAction::Type41.GetPointer(), UnitAction::Type42.GetPointer()
            };
            const auto& lists = table.Logic[Actions];
            for (std::size_t i = 0; i < lists.size(); ++i)
            {
                for (std::size_t j = 0; j < table.LogicCounts[Actions][i]; ++j)
                {
                    const auto object = lists[i][j];
                    if (object && std::ranges::find(types, object->Methods) != types.end())
                    {
                        auto& owner = object.As<UnitAction>()->Script;
                        if (owner == oldHeader)
                        {
                            owner = newHeader;
                        }
                    }
                }
            }
        }

        /// @param table Dispatch lists copied from the outgoing stage.
        /// @param storage Lifetime for a filtered array if the stage has travel volumes.
        /// @return False before changing the live script if the additional table does not fit.
        /// @note At 0x1E8048 BLACK tests each armed area in place. Keep the original
        ///       objects, including their Armed and Inside bits. Only the forward mission
        ///       can request a new bank or advance to a different checkpoint.
        bool FilterTravel(MissionObjects& table, GAllocation& storage)
        {
            const auto travel = [](GPointer<AreaTrigger> area)
            {
                return area && area->Object.Methods == AreaTrigger::Methods.GetPointer() && area->Operation != AreaTrigger::Action::Fire;
            };
            for (std::size_t i = 0; i < table.Triggers.size(); ++i)
            {
                auto& list = table.Triggers[i];
                auto& count = table.TriggerCounts[i];
                if (!list || !count)
                    continue;
                const std::span source(list.Get(), count);
                const auto removable = std::ranges::count_if(source, travel);
                if (!removable)
                    continue;
                count -= static_cast<std::uint16_t>(removable);
                if (count == 0)
                {
                    list = nullptr;
                    continue;
                }
                if (!storage.Reserve(*GetRunner().Machine, count * sizeof(GPointer<AreaTrigger>)))
                    return false;
                list = GPointer<GPointer<AreaTrigger>>(storage.GetAddress());
                std::ranges::remove_copy_if(source, list.Get(), travel);
            }
            return true;
        }

        /// @param objects Table passed by the title.
        /// @return The additional tables for the current world, only on a call for the original pair.
        std::span<const MissionObjects> GetTables(GPointer<MissionObjects> objects) noexcept
        {
            const auto* world = World::Get();
            if (!world || !objects || objects.Get() != MissionObjects::Get())
                return {};
            return UnitResidency::GetRetainedObjects(*world);
        }

        /// @param objects Borrowed table in guest memory.
        /// @return Mutable argument for the native script functions.
        GPointer<MissionObjects> GetTable(const MissionObjects& objects) noexcept
        {
            return GPointer<const MissionObjects>::Of(&objects).As<MissionObjects>();
        }

        /// @param original Hook on a two-list lookup by key.
        /// @param objects Table being searched.
        /// @param low Lower half of the target identity.
        /// @param high Upper half of the target identity.
        /// @return Original match first, then any match in a retained script.
        auto Find(auto& original, GPointer<MissionObjects> objects, std::uint32_t low, std::uint32_t high)
        {
            auto match = original(objects, low, high);
            if (!match)
            {
                for (const auto& table : GetTables(objects))
                {
                    match = original(GetTable(table), low, high);
                    if (match)
                        break;
                }
            }
            return match;
        }
    }

    bool ScriptTables::Split(const MissionObjects& registry, const UnitSlot& slot, const black::LevelArena& arena) noexcept
    {
        if (!UnitStorage::Size(arena))
            return false;
        Regular = registry;
        Earlier = {};
        bool valid = true;
        const auto take = [&](auto expected, auto& list, auto& count, auto& destination, auto& length)
        {
            const auto address = list.GetAddress();
            const bool owned = address >= arena.Base.GetAddress() && address < arena.End.GetAddress();
            if (!owned || list != expected)
            {
                valid &= !owned;
                return;
            }
            if (std::uint64_t(address) + count * sizeof(GPointer<void>) > arena.Top.GetAddress())
            {
                valid = false;
                return;
            }
            destination = std::exchange(list, nullptr);
            length = std::exchange(count, 0);
        };
        const auto pair = [&](auto expected, auto& lists, auto& counts, auto& destinations, auto& lengths)
        {
            for (std::size_t i = 0; i < lists.size(); ++i)
            {
                take(expected, lists[i], counts[i], destinations[i], lengths[i]);
            }
            valid &= !expected || (bool(destinations[0]) != bool(destinations[1]));
        };
        pair(slot.Triggers, Regular.Triggers, Regular.TriggerCounts, Earlier.Triggers, Earlier.TriggerCounts);
        constexpr std::array Logic = { 1, 0, 2, 3, 4 };
        for (std::size_t i = 0; i < Logic.size(); ++i)
        {
            pair(slot.Lists.Logic[Logic[i]], Regular.Logic[i], Regular.LogicCounts[i], Earlier.Logic[i], Earlier.LogicCounts[i]);
        }
        const auto spawns = slot.Lists.Spawns;
        take(spawns, Regular.Spawns, Regular.SpawnCount, Earlier.Spawns, Earlier.SpawnCount);
        take(spawns, Regular.OtherSpawns, Regular.OtherSpawnCount, Earlier.OtherSpawns, Earlier.OtherSpawnCount);
        valid &= !spawns || (bool(Earlier.Spawns) != bool(Earlier.OtherSpawns));
        pair(slot.Lists.Effects[0], Regular.Effects, Regular.EffectCounts, Earlier.Effects, Earlier.EffectCounts);
        pair(slot.Lists.Props, Regular.Props, Regular.PropCounts, Earlier.Props, Earlier.PropCounts);
        for (std::size_t i = 0; i < Regular.OtherEffects.size(); ++i)
        {
            pair(slot.Lists.Effects[i + 1], Regular.OtherEffects[i], Regular.OtherEffectCounts[i], Earlier.OtherEffects[i], Earlier.OtherEffectCounts[i]);
        }
        const auto& other = slot.Lists.Other;
        const std::array remaining = { other[0], slot.Volumes, slot.Lists.Orders, other[1], other[2], other[3] };
        for (std::size_t i = 0; i < remaining.size(); ++i)
        {
            pair(remaining[i], Regular.Other[i], Regular.OtherCounts[i], Earlier.Other[i], Earlier.OtherCounts[i]);
        }
        return valid;
    }

    bool UnitDispatch::Take(UnitSlot& source, UnitSlot& destination, MissionObjects& table, bool actors)
    {
        auto* objects = MissionObjects::Get();
        if (!objects || !source.Stage || !source.Stage->Spawn || source.StageArena >= black::LevelMemory::Instance->Arenas.size())
            return false;
        const auto& arena = black::LevelMemory::Instance->Arenas[source.StageArena];
        ScriptTables split;
        if (!split.Split(*objects, source, arena))
            return false;
        const bool keep = actors && CharacterPool::Get();
        GAllocation filtered;
        if ((!keep && source.Lists.Spawns) || !FilterTravel(split.Earlier, filtered) || !stage.Take(source))
            return false;

        areas = std::move(filtered);
        destination.Stage = source.Stage;
        destination.Volumes = source.Volumes;
        destination.VolumeCount = source.VolumeCount;
        destination.Triggers = source.Triggers;
        destination.TriggerCount = source.TriggerCount;
        destination.Lists = source.Lists;
        Rebind(split.Earlier, source.GetScript(), destination.GetScript());
        table = split.Earlier;
        *objects = split.Regular;
        characters = keep;
        return true;
    }

    void UnitDispatch::Stop(UnitSlot& slot, MissionObjects& table)
    {
        {
            const Reset reset(slot, table);
            UnitSlot::ResetScript(slot.GetScript());
        }
        if (characters)
        {
            CharacterPool::ReleaseUnit(*CharacterPool::Current, slot.Resident);
            characters = false;
        }
    }

    void UnitDispatch::Release()
    {
        stage.Release();
        areas.Reset();
    }

    bool UnitDispatch::Install(HookGroup& hooks)
    {
        constexpr std::array Sites = { FirstTable, FirstUnlink, NextTable, NextUnlink };
        if (!MissionObjects::Current || !MissionObjects::Update || !MissionObjects::UpdateContinuous || !UnitSlot::ResetScript ||
            !AreaTrigger::Methods || !UnitAction::Type27 || !UnitAction::Type39 || !UnitAction::Type40 || !UnitAction::Type41 ||
            !UnitAction::Type42 || !game::Present(game::CodeSearch(*GetRunner().Machine), "unit scripts", Sites))
            return false;
        Reset::Install(hooks, FirstTable, FirstUnlink);
        Reset::Install(hooks, NextTable, NextUnlink);
        hooks.HookFunction(MissionObjects::Update, [](auto& original, GPointer<MissionObjects> objects, float seconds, GPointer<void> movement)
        {
            original(objects, seconds, movement);
            for (const auto& table : GetTables(objects))
            {
                MissionObjects::Update(GetTable(table), seconds, movement);
            }
        });
        hooks.HookFunction(MissionObjects::UpdateContinuous, [](auto& original, GPointer<MissionObjects> objects, GPointer<void> movement)
        {
            original(objects, movement);
            for (const auto& table : GetTables(objects))
            {
                MissionObjects::UpdateContinuous(GetTable(table), movement);
            }
        });
        return true;
    }

    bool UnitDispatch::InstallActors(HookGroup& hooks)
    {
        constexpr std::array Sites = { BrainOrder };
        if (!CharacterPool::Current || !CharacterPool::ReleaseUnit || !MissionObjects::FindOrder ||
            !MissionObjects::FindTarget || !MissionObjects::FindArea || !MissionObjects::ClearTarget ||
            !game::Present(game::CodeSearch(*GetRunner().Machine), "unit actors", Sites))
            return false;
        hooks.HookFunction(MissionObjects::ClearTarget, [](auto& original, GPointer<MissionObjects> objects, GPointer<Character> actor)
        {
            if (!actor || actor->TargetID < 0 || actor->TargetID >= std::numeric_limits<std::uint32_t>::digits)
                return;
            original(objects, actor);
            for (const auto& table : GetTables(objects))
            {
                original(GetTable(table), actor);
            }
        });
        const auto lookup = [](auto& original, GPointer<MissionObjects> objects, std::uint32_t low, std::uint32_t high)
        {
            return Find(original, objects, low, high);
        };
        hooks.HookFunction(MissionObjects::FindTarget, lookup);
        hooks.HookFunction(MissionObjects::FindArea, lookup);
        hooks.HookFunction(MissionObjects::FindOrder, [](auto& original, GPointer<MissionObjects> header, std::uint32_t low, std::uint32_t high)
        {
            auto order = original(header, low, high);
            auto* world = World::Get();
            if (order || !world || original.GetFrame().GetReturnAddress() != BrainOrder.Address)
                return order;
            // The brain at 0x193910 asks both ready banks in order. Give the second
            // bank priority if this is the first.
            auto& banks = world->Slots;
            if (header.As<void>() != banks[1].GetScript() && (header.As<void>() != banks[0].GetScript() || banks[1].State == UnitSlot::Ready))
                return order;
            for (const auto& slot : UnitResidency::GetRetained(*world))
            {
                if (slot.Stage)
                {
                    const auto earlier = GPointer<const void>::Of(&slot.Volumes).As<MissionObjects>();
                    order = original(earlier, low, high);
                    if (order)
                        break;
                }
            }
            return order;
        });
        return true;
    }
}
