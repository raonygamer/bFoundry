#include <foundry/debug/PropDirector.hpp>

#include <foundry/GAllocator.hpp>
#include <foundry/Logger.hpp>
#include <foundry/Runner.hpp>
#include <foundry/black/Equipment.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/black/Physics.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <set>
#include <span>
#include <utility>

namespace foundry::debug
{
    namespace
    {
        using namespace black;

        /// Where each constructor has looked its model up, the key's first match in any resident unit, in EAX.
        constexpr std::array<game::CodeSite, 2> Lookups = { { { { 0x001CFFBE }, "8B 8B 14 01 00 00 89 83 18 01 00 00 8B 51 48 89 53 08" }, { { 0x001D17E2 }, "89 86 18 01 00 00 8A 48 69 88 8E F5 01 00 00" } } };

        /// @param low A key's low half.
        /// @param high Its high half.
        /// @return The whole key.
        constexpr std::uint64_t Join(std::uint32_t low, std::uint32_t high)
        {
            return (static_cast<std::uint64_t>(high) << 32) | low;
        }

        /// @param bytes How much.
        /// @param blocks Receives the allocation, for its release.
        /// @return Cleared title storage aligned to 16 bytes, or null.
        GPointer<std::byte> Reserve(std::uint32_t bytes, std::vector<GPointer<std::byte>>& blocks)
        {
            constexpr std::uint32_t Mask = 15;
            const GPointer<std::byte> block = GAllocator::Allocate<std::byte>(bytes + Mask);
            if (!block)
            {
                return nullptr;
            }
            blocks.push_back(block);
            const GPointer<std::byte> aligned = block + ((0u - block.GetAddress()) & Mask);
            std::memset(aligned.Get(), 0, bytes);
            return aligned;
        }

        /// @param slot A unit's slot.
        /// @return Whether the unit's file and props are in memory.
        bool IsResident(const UnitSlot& slot)
        {
            return slot.State == UnitSlot::Ready && slot.Resident > 0 && slot.Geometry;
        }

        /// @param slot A resident unit's slot.
        /// @return The placements of the unit's file.
        std::span<PropPlacement> GetPlacements(const UnitSlot& slot)
        {
            const UnitFile& unit = *slot.Geometry.As<UnitFile>();
            return { GPointer<PropPlacement>(unit.Props).Get(), unit.PropCount };
        }

        /// @param matrix A placement.
        /// @return Whether the game can take it: finite and within a level.
        bool IsSound(const PropDirector::Matrix& matrix)
        {
            return std::ranges::all_of(matrix, [](const std::array<float, 4>& row)
            {
                return std::ranges::all_of(row, [](float value)
                {
                    return std::isfinite(value) && std::abs(value) < 100000.f;
                });
            });
        }

        /// Calls back with each of a resident unit's own props.
        ///
        /// @param slot The unit's slot.
        /// @param visit Called with each prop until it returns true.
        template <typename Visitor>
        void ForEachProp(const UnitSlot& slot, Visitor&& visit)
        {
            for (std::int32_t index = 0; slot.Compact && index < slot.CompactCount; ++index)
            {
                if (visit(slot.Compact[index].Object))
                {
                    return;
                }
            }
            for (std::int32_t index = 0; slot.Compound && index < slot.CompoundCount; ++index)
            {
                if (visit(slot.Compound[index].Object))
                {
                    return;
                }
            }
        }
    }

    /// What the constructor running on this thread is given in place of what it asks for.
    struct PropDirector::Construction
    {
        GPointer<PropModel> Model;                 ///< The unit's own model.
        std::vector<GPointer<std::byte>>& Blocks;  ///< Receives the storage it takes.
        static thread_local Construction* Current; ///< The one under way, or null.
    };

    thread_local PropDirector::Construction* PropDirector::Construction::Current = nullptr;

    /// An added prop, kept until its level is gone: physics, decals and characters may go on naming it.
    struct PropDirector::Object
    {
        int Unit;                                ///< The unit whose model it has.
        std::uint64_t Shape;                     ///< The model's ResourceKey.
        GPointer<UnitProp> Prop;                 ///< The prop.
        GPointer<PropPlacement> Placement;       ///< Where it stands.
        std::vector<GPointer<std::byte>> Blocks; ///< Everything it is made of, as allocated.
        bool Used;                               ///< Whether an instance key names it.

        /// Gives the storage back.
        ~Object()
        {
            std::ranges::for_each(Blocks, GAllocator::Free<std::byte>);
        }
    };

    /// A unit's own prop moved.
    struct PropDirector::Change
    {
        std::vector<GPointer<std::byte>> Blocks; ///< Placement's storage, as allocated.
        GPointer<PropPlacement> Placement;       ///< Where it stands now.
        GPointer<PropPlacement> Original;        ///< Its placement in the unit's file.
        GPointer<UnitProp> Prop;                 ///< The prop, or null once its unit has left.
    };

    PropDirector::PropDirector() = default;

    PropDirector::~PropDirector() = default;

    void PropDirector::Install(HookGroup& hooks)
    {
        if (!Allocator::Reserve || !UnitSlot::Deactivate || !CompactProp::Construct || !CompoundProp::Construct || !CompactProp::Methods || !CompoundProp::Methods ||
            !UnitProp::Attach || !UnitProp::Detach || !UnitProp::RegisterPhysics || !PhysicsSystem::Current || !game::Present(game::CodeSearch(*GetRunner().Machine), "props", Lookups))
        {
            return;
        }
        // Its arena branch leaves XMM alone, which its callers may know.
        hooks.HookFunction(Allocator::Reserve, [](auto& original, GPointer<void> arenas, std::uint32_t bytes) -> GPointer<void>
        {
            Construction* const construction = Construction::Current;
            return construction ? Reserve(bytes, construction->Blocks).As<void>() : original(arenas, bytes);
        }, bjit::guest::BindingTraits());
        for (const game::CodeSite& site : Lookups)
        {
            hooks.HookInstruction(site.Address, [](bjit::hook::InstructionContext& context)
            {
                if (const Construction* const construction = Construction::Current)
                {
                    context.GetRegister(bjit::guest::Register::EAX) = construction->Model.GetAddress();
                }
            });
        }
        hooks.HookFunction(UnitSlot::Deactivate, [this](auto& original, GPointer<UnitSlot> slot)
        {
            Leave(*slot);
            original(slot);
        });
        installed = true;
    }

    void PropDirector::Frame()
    {
        if (World::Current && !World::Get())
        {
            added.clear();
            objects.clear();
            changes.clear();
        }
    }

    void PropDirector::Leave(const UnitSlot& slot)
    {
        for (const auto& object : objects)
        {
            if (object->Unit == slot.Resident)
            {
                Hide(*object->Prop);
                object->Used = false;
            }
        }
        std::erase_if(added, [](const auto& entry)
        {
            return !entry.second->Used;
        });
        for (auto& [key, change] : changes)
        {
            ForEachProp(slot, [&](UnitProp& prop)
            {
                const bool found = &prop == change.Prop.Get();
                if (found)
                {
                    // The unit may stay in memory and start again in another level's run.
                    prop.Placement = change.Original;
                    change.Prop = nullptr;
                }
                return found;
            });
        }
    }

    GPointer<PropModel> PropDirector::FindModel(const UnitSlot& slot, std::uint64_t model)
    {
        if (!IsResident(slot))
        {
            return nullptr;
        }
        const GPointer<ModelDictionary> dictionary(slot.Geometry.As<UnitFile>()->Models);
        if (!dictionary)
        {
            return nullptr;
        }
        const std::span entries(dictionary->Entries.Get(), dictionary->Count);
        const auto found = std::ranges::find(entries, model, &ModelEntry::ID);
        if (found == entries.end())
        {
            return nullptr;
        }
        const GPointer<PropModel> shape = found->Object.As<PropModel>();
        return shape->IsRegistered() ? nullptr : shape;
    }

    std::vector<std::uint64_t> PropDirector::GetModels(const UnitSlot& slot)
    {
        if (!IsResident(slot))
        {
            return {};
        }
        // The dictionary may hold other models: only what the unit's own props show is known to be a prop's.
        std::set<std::uint64_t> models;
        for (const PropPlacement& placement : GetPlacements(slot))
        {
            models.insert(Join(placement.Keys[0], placement.Keys[1]));
        }
        std::erase_if(models, [&slot](std::uint64_t model)
        {
            return !FindModel(slot, model);
        });
        return { models.begin(), models.end() };
    }

    UnitProp* PropDirector::Find(std::uint64_t key) const
    {
        if (const auto found = added.find(key); found != added.end())
        {
            return found->second->Prop.Get();
        }
        World* const world = World::Current ? World::Get() : nullptr;
        UnitProp* result = nullptr;
        for (std::size_t index = 0; world && !result && index < world->Slots.size(); ++index)
        {
            if (IsResident(world->Slots[index]))
            {
                ForEachProp(world->Slots[index], [&](UnitProp& prop)
                {
                    const bool same = Join(prop.Key[0], prop.Key[1]) == key;
                    result = same ? &prop : nullptr;
                    return same;
                });
            }
        }
        return result;
    }

    UnitSlot* PropDirector::FindSlot(int unit)
    {
        World* const world = World::Current ? World::Get() : nullptr;
        if (!world)
        {
            return nullptr;
        }
        const auto found = std::ranges::find_if(world->Slots, [unit](const UnitSlot& slot)
        {
            return IsResident(slot) && slot.Resident == unit;
        });
        return found != world->Slots.end() ? &*found : nullptr;
    }

    PropDirector::Object* PropDirector::Take(const UnitSlot& slot, std::uint64_t model, GPointer<PropModel> shape)
    {
        const auto spare = std::ranges::find_if(objects, [&](const std::unique_ptr<Object>& object)
        {
            return !object->Used && object->Unit == slot.Resident && object->Shape == model && object->Prop->Model == shape.As<void>();
        });
        if (spare != objects.end())
        {
            return spare->get();
        }
        auto object = std::make_unique<Object>(slot.Resident, model);
        const bool compact = shape->IsCompact();
        object->Placement = Reserve(sizeof(PropPlacement), object->Blocks).As<PropPlacement>();
        object->Prop = Reserve(compact ? sizeof(CompactProp) : sizeof(CompoundProp), object->Blocks).As<UnitProp>();
        if (!object->Placement || !object->Prop)
        {
            return nullptr;
        }
        object->Placement->Keys = { static_cast<std::uint32_t>(model), static_cast<std::uint32_t>(model >> 32), 0, 0 };
        object->Prop->Methods = (compact ? CompactProp::Methods : CompoundProp::Methods).GetPointer();
        Construction construction = { shape, object->Blocks };
        Construction::Current = &construction;
        if (compact)
        {
            CompactProp::Construct(object->Prop, object->Placement);
        }
        else
        {
            CompoundProp::Construct(object->Prop, object->Placement, nullptr);
        }
        Construction::Current = nullptr;
        return objects.emplace_back(std::move(object)).get();
    }

    bool PropDirector::Add(UnitSlot& slot, std::uint64_t key, std::uint64_t model, const Matrix& matrix)
    {
        const GPointer<PropModel> shape = installed && slot.Active != 0 ? FindModel(slot, model) : nullptr;
        if (!shape || key == 0 || !IsSound(matrix) || !*PhysicsSystem::Current || Find(key))
        {
            return false;
        }
        Object* const object = Take(slot, model, shape);
        if (!object)
        {
            return false;
        }
        object->Placement->Matrix = matrix;
        object->Placement->Keys[2] = static_cast<std::uint32_t>(key);
        object->Placement->Keys[3] = static_cast<std::uint32_t>(key >> 32);
        object->Used = true;
        added.emplace(key, object);
        Show(*object->Prop);
        return true;
    }

    bool PropDirector::Move(std::uint64_t key, const Matrix& matrix)
    {
        UnitProp* const prop = installed && IsSound(matrix) ? Find(key) : nullptr;
        if (!prop)
        {
            return false;
        }
        const auto own = added.find(key);
        GPointer<PropPlacement> placement = own != added.end() ? own->second->Placement : nullptr;
        if (!placement)
        {
            Change& change = changes[key];
            if (!change.Placement)
            {
                change.Placement = Reserve(sizeof(PropPlacement), change.Blocks).As<PropPlacement>();
            }
            if (!change.Placement)
            {
                return false;
            }
            if (change.Prop.Get() != prop)
            {
                change.Prop = GPointer<UnitProp>::Of(prop);
                change.Original = prop->Placement;
                *change.Placement = *prop->Placement;
            }
            placement = change.Placement;
        }
        const bool shown = prop->Active != 0;
        Hide(*prop);
        placement->Matrix = matrix;
        prop->Placement = placement;
        if (shown)
        {
            Show(*prop);
        }
        return true;
    }

    bool PropDirector::Remove(std::uint64_t key)
    {
        UnitProp* const prop = installed ? Find(key) : nullptr;
        if (!prop)
        {
            return false;
        }
        const bool shown = prop->Active != 0;
        Hide(*prop);
        if (const auto own = added.find(key); own != added.end())
        {
            own->second->Used = false;
            added.erase(own);
        }
        return shown;
    }

    bool PropDirector::Restore(std::uint64_t key)
    {
        UnitProp* const prop = installed && !added.contains(key) ? Find(key) : nullptr;
        if (!prop)
        {
            return false;
        }
        Hide(*prop);
        if (const auto change = changes.find(key); change != changes.end() && change->second.Prop.Get() == prop)
        {
            prop->Placement = change->second.Original;
            change->second.Prop = nullptr;
        }
        Show(*prop);
        return true;
    }

    void PropDirector::Show(UnitProp& prop)
    {
        const GPointer<UnitProp> object = GPointer<UnitProp>::Of(&prop);
        prop.Methods->Reset(object);
        if (prop.Static == 0 && !prop.Methods->SkipPhysics(object))
        {
            UnitProp::RegisterPhysics(8, -1, *PhysicsSystem::Current, object, 0);
        }
        UnitProp::Attach(object, *World::Current);
        prop.Active = 1;
    }

    void PropDirector::Hide(UnitProp& prop)
    {
        if (prop.Active != 0)
        {
            UnitProp::Detach(GPointer<UnitProp>::Of(&prop), *World::Current, 1);
        }
    }
}
