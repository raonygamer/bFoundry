#include <foundry/assets/Props.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Runner.hpp>
#include <foundry/assets/ModelArchive.hpp>
#include <foundry/assets/detail/ArchivePlan.hpp>
#include <foundry/assets/detail/PropPlan.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/black/Physics.hpp>
#include <foundry/fixes/PhysicsCapacity.hpp>
#include <foundry/fixes/UnitResidency.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>
#include <set>
#include <utility>

namespace foundry::assets
{
    /// Standalone construction shares the title's model, physics and spatial paths.
    namespace
    {
        using namespace black;
        using game::CodeSite;

        /// EAX after each constructor's model lookup. The first match in another
        /// resident unit can have the same key but a different set of materials.
        constexpr std::array<CodeSite, 2> Lookups = { {
            { 0x001CFFBE, "8B 8B 14 01 00 00 89 83 18 01 00 00 8B 51 48 89 53 08" },
            { 0x001D17E2, "89 86 18 01 00 00 8A 48 69 88 8E F5 01 00 00" },
        } };

        /// The compact and compound constructors write the requested alignment
        /// into the loader's selected arena before asking for each physics block.
        constexpr std::array<CodeSite, 5> Alignments = { {
            { 0x001D008A, "89 4A 14 E8 ? ? ? ? 33 C9 51 89 44 24 0C" },
            { 0x001D00D5, "89 4A 14 E8 ? ? ? ? 89 44 24 08 8D 44 24 08" },
            { 0x001D1ADC, "89 4A 14 E8 ? ? ? ? 33 C9 51 89 44 24 0C" },
            { 0x001D1B34, "89 4A 14 E8 ? ? ? ? 6A 40 68 ? ? ? ? 89" },
            { 0x001D1B80, "89 4A 14 E8 ? ? ? ? 89 44 24 08 8D 44 24 08" },
        } };
        /// Separate immediate store of 16 for the compound's per-state storage.
        constexpr CodeSite StateAlignment = { 0x001D1A1B, "C7 41 14 10 00 00 00 8B 96 18 01 00 00 0F B6 42 68" };

        /// One constructor on this title thread. All its allocations were reserved
        /// together before entering guest code, including the 16-byte padding.
        struct Construction
        {
            GPointer<PropModel> Model;                 ///< Private model, or a native unit's exact model.
            GPointer<std::byte> Cursor;                ///< Next aligned location.
            std::uint32_t Remaining;                   ///< Bytes not yet assigned.
            static thread_local Construction* Current; ///< Null in the concurrent disc loader.

            Construction* Previous = std::exchange(Current, this); ///< Nested calls restore the previous context.

            /// Restores the original allocation path on any exit.
            ~Construction()
            {
                Current = Previous;
            }

            /// @param bytes Size requested by the constructor.
            /// @return Aligned block within this instance, or null outside its plan.
            GPointer<void> Allocate(std::uint32_t bytes) noexcept
            {
                if (bytes > Remaining)
                {
                    return nullptr;
                }
                const auto start = Cursor;
                const auto aligned = (bytes + 15u) & ~15u;
                Cursor = Cursor + aligned;
                Remaining -= aligned;
                return start;
            }

            /// @param object Empty, correctly sized object with its virtual table.
            /// @param placement Model, key and transform supplied to the constructor.
            void Construct(GPointer<UnitProp> object, GPointer<PropPlacement> placement)
            {
                if (Model->IsCompact())
                {
                    CompactProp::Construct(object, placement);
                }
                else
                {
                    // A null group selects the title's independent fixture path.
                    CompoundProp::Construct(object, placement, nullptr);
                }
            }
        };

        thread_local Construction* Construction::Current = nullptr;

        /// @param low A key's low half.
        /// @param high Its high half.
        /// @return Complete key in disc order.
        constexpr std::uint64_t Join(std::uint32_t low, std::uint32_t high)
        {
            return (std::uint64_t(high) << 32) | low;
        }

        /// @param slot Regular or retained streaming slot.
        /// @return Whether this slot has a complete unit file.
        bool IsResident(const UnitSlot& slot)
        {
            return slot.State == UnitSlot::Ready && slot.Resident > 0 && slot.Geometry;
        }

        /// @param matrix Requested axes and position.
        /// @return Whether the transform is finite, within a level and nonsingular.
        bool IsSound(const Props::Matrix& matrix)
        {
            for (const auto& row : matrix)
            {
                for (const auto value : row)
                {
                    if (!std::isfinite(value) || std::abs(value) >= 100000.f)
                    {
                        return false;
                    }
                }
            }
            const auto& x = matrix[0];
            const auto& y = matrix[1];
            const auto& z = matrix[2];
            const auto determinant = x[0] * (y[1] * z[2] - y[2] * z[1]) - x[1] * (y[0] * z[2] - y[2] * z[0]) + x[2] * (y[0] * z[1] - y[1] * z[0]);
            return std::abs(determinant) > std::numeric_limits<float>::epsilon();
        }

        /// @tparam T Compact or compound prop.
        /// @param start Beginning of the native array.
        /// @param count Number of constructed objects.
        /// @param key Instance key.
        /// @return Native object with this key, or null.
        template <typename T>
        UnitProp* Search(GPointer<T> start, std::int32_t count, std::uint64_t key)
        {
            for (std::int32_t i = 0; start && i < count; ++i)
            {
                auto& object = start[i].Object;
                if (Join(object.Key[0], object.Key[1]) == key)
                {
                    return &object;
                }
            }
            return nullptr;
        }

        /// @param key Native instance key.
        /// @param unit Receives the owning unit on success.
        /// @return Prop from a regular or retained slot, or null.
        UnitProp* FindNative(std::uint64_t key, int& unit)
        {
            const auto* world = World::Current ? World::Get() : nullptr;
            if (!world)
            {
                return nullptr;
            }
            const auto slots = fixes::UnitResidency::Capture(*world);
            for (std::size_t i = 0; i < slots.GetSize(); ++i)
            {
                const auto& slot = slots[i];
                if (!IsResident(slot))
                {
                    continue;
                }
                auto* prop = Search(slot.Compact, slot.CompactCount, key);
                if (!prop)
                {
                    prop = Search(slot.Compound, slot.CompoundCount, key);
                }
                if (prop)
                {
                    unit = slot.Resident;
                    return prop;
                }
            }
            return nullptr;
        }
    }

    /// Added objects stay allocated after detachment. Physics, decals and
    /// characters can still hold addresses inside them until world teardown.
    struct Props::Object
    {
        Batch* Owner;            ///< Owns the model, storage and spare list.
        GPointer<UnitProp> Prop; ///< Constructed compact or compound object.
        int Unit;                ///< Destination unit for the present placement.
        Object* Next;            ///< Next unused instance of this exact model.
    };

    /// Extra transform for a native prop, kept separate from the disc placement.
    struct Props::Change
    {
        GPointer<PropPlacement> Placement; ///< Applied placement.
        GPointer<PropPlacement> Original;  ///< Placement to restore before releasing the unit.
        GPointer<UnitProp> Prop;           ///< Original object.
        int Unit;                          ///< Owner of the original object.
    };

    /// Each imported source has independent model identities, including duplicate
    /// names across levels. The batch with no source stores native additions.
    struct Props::Batch
    {
        Source Origin = {};                                  ///< Zero unit for local objects.
        PropPlan Index;                                      ///< Model key per source placement.
        std::vector<ModelArchive> Archives;                  ///< GPU-visible model and texture pages.
        std::map<std::uint64_t, GPointer<PropModel>> Models; ///< Prepared models by exact key.
        std::vector<GAllocation> Pages;                      ///< Stable CPU pages in order of reservation.
        std::uint32_t Used = 0;                              ///< Aligned cursor in the last page.
        std::deque<Object> Objects;                          ///< Stable host records.
        std::map<GPointer<void>, Object*> Available;         ///< Detached objects indexed by model address.

        /// @param bytes Total aligned size checked before the first guest call.
        /// @return Zeroed, private storage or null, without changing active objects.
        GPointer<std::byte> Reserve(std::uint32_t bytes)
        {
            constexpr auto Mask = bjit::guest::PageSize - 1u;
            if (!bytes || bytes > std::numeric_limits<std::uint32_t>::max() - Mask)
            {
                return nullptr;
            }
            if (Pages.empty() || bytes > Pages.back().GetSize() - Used)
            {
                GAllocation page;
                if (!page.Reserve(*GetRunner().Machine, (bytes + Mask) & ~Mask))
                {
                    return nullptr;
                }
                Pages.push_back(std::move(page));
                Used = 0;
            }
            const GPointer<std::byte> base(Pages.back().GetAddress());
            const auto result = base + Used;
            Used += bytes;
            return result;
        }

        /// @param model Resource key used by the constructor.
        /// @param shape Exact source of all model pointers in the new prop.
        /// @return Inactive object for this model, or null when storage is unavailable.
        Object* Take(std::uint64_t model, GPointer<PropModel> shape)
        {
            auto& spare = Available[shape];
            if (spare)
            {
                return std::exchange(spare, spare->Next);
            }
            const auto size = PropPlan::Storage(shape);
            const auto base = Reserve(size);
            if (!base)
            {
                return nullptr;
            }
            Construction construction = { shape, base, size };
            const auto placement = construction.Allocate(sizeof(PropPlacement)).As<PropPlacement>();
            const bool compact = shape->IsCompact();
            const auto object = construction.Allocate(compact ? sizeof(CompactProp) : sizeof(CompoundProp)).As<UnitProp>();
            placement->Keys = { static_cast<std::uint32_t>(model), static_cast<std::uint32_t>(model >> 32), 0, 0 };
            object->Methods = (compact ? CompactProp::Methods : CompoundProp::Methods).GetPointer();
            construction.Construct(object, placement);
            if (object->Model != shape.As<void>() || object->Placement != placement)
            {
                return nullptr;
            }
            return &Objects.emplace_back(this, object, 0, nullptr);
        }

        /// @param object Detached instance to reuse only for the same model.
        void Put(Object& object)
        {
            auto& spare = Available[object.Prop->Model];
            object.Next = std::exchange(spare, &object);
        }
    };

    Props::Props() = default;

    Props::~Props() = default;

    void Props::Install(HookGroup& hooks)
    {
        if (installed || !Allocator::Reserve || !UnitSlot::Deactivate || !World::Current || !World::Unload ||
            !CompactProp::Construct || !CompoundProp::Construct || !CompactProp::Methods || !CompoundProp::Methods ||
            !UnitProp::Attach || !UnitProp::Detach || !UnitProp::RegisterPhysics || !PhysicsSystem::Current)
        {
            return;
        }
        const game::CodeSearch code(*GetRunner().Machine);
        constexpr std::array StateSites = { StateAlignment };
        if (!game::Present(code, "prop models", Lookups) || !game::Present(code, "prop alignment", Alignments) || !game::Present(code, "prop states", StateSites))
        {
            return;
        }
        // The arena branch leaves XMM untouched. The caller can rely on that.
        hooks.HookFunction(Allocator::Reserve, [](auto& original, GPointer<void> arenas, std::uint32_t bytes) -> GPointer<void>
        {
            auto* construction = Construction::Current;
            return construction ? construction->Allocate(bytes) : original(arenas, bytes);
        }, bjit::guest::BindingTraits());
        for (const auto& site : Lookups)
        {
            hooks.HookInstruction(site.Address, [](bjit::hook::InstructionContext& context)
            {
                if (const auto* construction = Construction::Current)
                {
                    context.GetRegister(bjit::guest::Register::EAX) = construction->Model.GetAddress();
                }
            });
        }
        // The private blocks are already aligned. Leave the concurrent loader's
        // selection alone, even while constructing a prop on the title thread.
        const auto preserve = [&hooks](CodeSite site, std::uint32_t length)
        {
            hooks.HookInstruction(site.Address, [next = site.Address + length](bjit::hook::InstructionContext& context)
            {
                if (Construction::Current)
                {
                    context.ContinueAt(next);
                }
            });
        };
        for (const auto& site : Alignments)
        {
            preserve(site, 3);
        }
        preserve(StateAlignment, 7);
        hooks.HookFunction(UnitSlot::Deactivate, [this](auto& original, GPointer<UnitSlot> slot)
        {
            const auto unit = slot->Resident;
            original(slot);
            const auto* world = World::Get();
            if (unit > 0 && (!world || !fixes::UnitResidency::IsResident(*world, unit)))
            {
                Leave(unit);
            }
        });
        hooks.HookFunction(World::Unload, [this](auto& original, GPointer<World> world)
        {
            const bool current = world == *World::Current;
            if (current && world->UnloadState == 0x1D)
            {
                Leave(0);
            }
            const bool finished = original(world);
            if (current && finished)
            {
                batches.clear();
            }
            return finished;
        });
        installed = true;
    }

    void Props::Frame()
    {
        if (World::Current && !World::Get() && (!added.empty() || !changes.empty()))
        {
            added.clear();
            changes.clear();
            batches.clear();
        }
    }

    Props::Batch* Props::FindBatch(Source source) const noexcept
    {
        const auto found = std::ranges::find_if(batches, [source](const auto& batch)
        {
            return batch->Origin.Level == source.Level && batch->Origin.Unit == source.Unit;
        });
        return found == batches.end() ? nullptr : found->get();
    }

    Props::Batch& Props::Native()
    {
        if (auto* batch = FindBatch({}))
        {
            return *batch;
        }
        return *batches.emplace_back(std::make_unique<Batch>());
    }

    void Props::Leave(int unit)
    {
        std::erase_if(added, [unit](const auto& entry)
        {
            auto& object = *entry.second;
            if (unit && unit != object.Unit)
            {
                return false;
            }
            Hide(*object.Prop);
            if (unit && object.Owner->Origin.Unit)
            {
                object.Owner->Put(object);
            }
            return true;
        });
        std::erase_if(changes, [unit](const auto& entry)
        {
            const auto& change = entry.second;
            if (unit && unit != change.Unit)
            {
                return false;
            }
            if (change.Prop)
            {
                change.Prop->Placement = change.Original;
            }
            return true;
        });
        if (auto* native = FindBatch({}))
        {
            // The next file can reuse an address for a completely different model.
            native->Available.clear();
        }
    }

    bool Props::Prepare(Source source, std::span<const std::uint32_t> placements)
    {
        if (!installed || !source.Unit || placements.empty())
        {
            return false;
        }
        auto* batch = FindBatch(source);
        if (batch)
        {
            bool ready = true;
            for (const auto index : placements)
            {
                if (index >= batch->Index.Models.size())
                {
                    return false;
                }
                ready &= batch->Models.contains(batch->Index.Models[index]);
            }
            if (ready)
            {
                return true;
            }
        }
        const auto file = source.ReadGeometry();
        PropPlan index;
        if (!index.Read(file) || (batch && batch->Index.Models != index.Models))
        {
            return false;
        }
        std::vector<std::uint64_t> keys;
        for (const auto number : placements)
        {
            if (number >= index.Models.size())
            {
                return false;
            }
            const auto model = index.Models[number];
            if (!batch || !batch->Models.contains(model))
            {
                keys.push_back(model);
            }
        }
        std::ranges::sort(keys);
        keys.erase(std::ranges::unique(keys).begin(), keys.end());
        const auto& header = index.Header;
        ArchivePlan plan;
        if (!plan.Prepare(std::span(file).first(header.Animations), header.Textures, header.Models, keys))
        {
            return false;
        }
        for (const auto& record : plan.GetModels())
        {
            if (!PropPlan::Supports(record.Bytes))
            {
                return false;
            }
        }
        ModelArchive archive;
        if (!archive.Load(plan))
        {
            return false;
        }
        const auto geometry = archive.GetGeometry();
        if (!geometry || !geometry->Entries || geometry->Count != keys.size())
        {
            return false;
        }
        std::map<std::uint64_t, GPointer<PropModel>> prepared;
        for (const auto& entry : std::span(geometry->Entries.Get(), geometry->Count))
        {
            const auto model = entry.Object.As<PropModel>();
            if (!model || model->IsRegistered() || !PropPlan::Storage(model) || !prepared.emplace(entry.ID(), model).second)
            {
                return false;
            }
        }
        if (!batch)
        {
            batch = batches.emplace_back(std::make_unique<Batch>()).get();
            batch->Origin = source;
            batch->Index = std::move(index);
        }
        batch->Archives.push_back(std::move(archive));
        batch->Models.merge(prepared);
        return true;
    }

    GPointer<UnitProp> Props::Place(World& world, int unit, Source source, std::uint32_t placement, std::uint64_t key, const Matrix& matrix)
    {
        auto* batch = FindBatch(source);
        if (!installed || !batch || placement >= batch->Index.Models.size() || World::Get() != &world || !fixes::UnitResidency::IsResident(world, unit))
        {
            return nullptr;
        }
        const auto model = batch->Index.Models[placement];
        const auto found = batch->Models.find(model);
        return found == batch->Models.end() ? nullptr : Insert(*batch, unit, key, model, found->second, matrix);
    }

    GPointer<PropModel> Props::FindModel(const UnitSlot& slot, std::uint64_t model)
    {
        if (!IsResident(slot))
        {
            return nullptr;
        }
        const GPointer<ModelDictionary> dictionary(slot.Geometry.As<UnitFile>()->Models);
        if (!dictionary || !dictionary->Entries)
        {
            return nullptr;
        }
        const std::span entries(dictionary->Entries.Get(), dictionary->Count);
        const auto found = std::ranges::find(entries, model, &ModelEntry::ID);
        if (found == entries.end() || !found->Object)
        {
            return nullptr;
        }
        const auto shape = found->Object.As<PropModel>();
        return shape->IsRegistered() ? nullptr : shape;
    }

    std::vector<std::uint64_t> Props::GetModels(const UnitSlot& slot)
    {
        if (!IsResident(slot))
        {
            return {};
        }
        // A unit's dictionary can contain other kinds of geometry. Only the
        // keys from its own placements are known to be prop models.
        const auto unit = slot.Geometry.As<UnitFile>();
        std::set<std::uint64_t> models;
        for (const auto& placement : std::span(GPointer<PropPlacement>(unit->Props).Get(), unit->PropCount))
        {
            models.insert(Join(placement.Keys[0], placement.Keys[1]));
        }
        std::erase_if(models, [&slot](std::uint64_t model)
        {
            return !FindModel(slot, model);
        });
        return { models.begin(), models.end() };
    }

    UnitProp* Props::Find(std::uint64_t key) const
    {
        if (const auto found = added.find(key); found != added.end())
        {
            return found->second->Prop.Get();
        }
        int unit = 0;
        return FindNative(key, unit);
    }

    UnitSlot* Props::FindSlot(int unit)
    {
        auto* world = World::Current ? World::Get() : nullptr;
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

    GPointer<UnitProp> Props::Insert(Batch& batch, int unit, std::uint64_t key, std::uint64_t model, GPointer<PropModel> shape, const Matrix& matrix)
    {
        if (!key || !IsSound(matrix) || !*PhysicsSystem::Current || Find(key))
        {
            return nullptr;
        }
        auto* object = batch.Take(model, shape);
        if (!object)
        {
            return nullptr;
        }
        const auto placement = object->Prop->Placement;
        placement->Matrix = matrix;
        placement->Keys[2] = static_cast<std::uint32_t>(key);
        placement->Keys[3] = static_cast<std::uint32_t>(key >> 32);
        object->Unit = unit;
        if (!Show(*object->Prop))
        {
            batch.Put(*object);
            return nullptr;
        }
        added.emplace(key, object);
        return object->Prop;
    }

    bool Props::Add(UnitSlot& slot, std::uint64_t key, std::uint64_t model, const Matrix& matrix)
    {
        const auto shape = installed && slot.Active ? FindModel(slot, model) : nullptr;
        return shape && Insert(Native(), slot.Resident, key, model, shape, matrix);
    }

    bool Props::Move(std::uint64_t key, const Matrix& matrix)
    {
        if (!installed || !IsSound(matrix))
        {
            return false;
        }
        int unit = 0;
        const auto own = added.find(key);
        auto* prop = own == added.end() ? FindNative(key, unit) : own->second->Prop.Get();
        if (!prop || !prop->Placement)
        {
            return false;
        }
        auto placement = prop->Placement;
        if (own == added.end())
        {
            auto found = changes.find(key);
            if (found == changes.end())
            {
                placement = Native().Reserve(sizeof(PropPlacement)).As<PropPlacement>();
                if (!placement)
                {
                    return false;
                }
                *placement = *prop->Placement;
                changes.emplace(key, Change{ placement, prop->Placement, GPointer<UnitProp>::Of(prop), unit });
            }
            else
            {
                placement = found->second.Placement;
                if (found->second.Prop.Get() != prop)
                {
                    *placement = *prop->Placement;
                    found->second = { placement, prop->Placement, GPointer<UnitProp>::Of(prop), unit };
                }
            }
        }
        const bool shown = prop->Active != 0;
        Hide(*prop);
        placement->Matrix = matrix;
        prop->Placement = placement;
        return !shown || Show(*prop);
    }

    bool Props::Remove(std::uint64_t key)
    {
        auto* prop = installed ? Find(key) : nullptr;
        if (!prop)
        {
            return false;
        }
        const bool shown = prop->Active != 0;
        Hide(*prop);
        if (const auto own = added.find(key); own != added.end())
        {
            own->second->Owner->Put(*own->second);
            added.erase(own);
        }
        return shown;
    }

    bool Props::Restore(std::uint64_t key)
    {
        int unit = 0;
        auto* prop = installed && !added.contains(key) ? FindNative(key, unit) : nullptr;
        if (!prop)
        {
            return false;
        }
        Hide(*prop);
        if (const auto change = changes.find(key); change != changes.end() && change->second.Prop.Get() == prop)
        {
            prop->Placement = change->second.Original;
            // Another edit of the same native prop can reuse this transform.
            change->second.Prop = nullptr;
        }
        // A ready, prefetched slot may already have had its placement edited.
        // Its original activation pass will register the restored object.
        return !fixes::UnitResidency::IsResident(*World::Get(), unit) || Show(*prop);
    }

    bool Props::Show(UnitProp& prop)
    {
        if (prop.Active || !prop.Model || !prop.Placement || !prop.Methods || !prop.Methods->Reset || !prop.Methods->SkipPhysics ||
            !World::Current || !*World::Current || !UnitProp::Attach || !UnitProp::Detach)
        {
            return false;
        }
        const auto object = GPointer<UnitProp>::Of(&prop);
        prop.Methods->Reset(object);
        if (!prop.Static && !prop.Methods->SkipPhysics(object))
        {
            const auto system = PhysicsSystem::Current ? *PhysicsSystem::Current : nullptr;
            if (!system || !UnitProp::RegisterPhysics || !fixes::PhysicsCapacity::CanRegisterProp(*system))
            {
                return false;
            }
            UnitProp::RegisterPhysics(8, -1, system, object, 0);
            if (!prop.Physics || prop.Physics->Owner != object)
            {
                return false;
            }
        }
        UnitProp::Attach(object, *World::Current);
        prop.Active = 1;
        return true;
    }

    void Props::Hide(UnitProp& prop)
    {
        if (prop.Active && World::Current && *World::Current && UnitProp::Detach)
        {
            UnitProp::Detach(GPointer<UnitProp>::Of(&prop), *World::Current, 1);
        }
    }
}
