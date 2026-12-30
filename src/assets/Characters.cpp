#include <foundry/assets/detail/CharacterSet.hpp>
#include <foundry/assets/detail/FileView.hpp>

#include <foundry/black/Game.hpp>
#include <foundry/black/Sound.hpp>
#include <foundry/script/UnitEvents.hpp>

#include <algorithm>
#include <array>
#include <cstring>
#include <memory>

namespace foundry::assets
{
    /// A unit gets fresh mutable animation data, but borrows already relocated graphics.
    namespace
    {
        using namespace black;
        /// Shared cast cache, indexed by source stage and unit.
        using Library = std::map<Source, CharacterSet>;
        /// Bounded view into one immutable source file.
        using Bytes = std::span<const std::byte>;
        /// Destination field in a native character package.
        using Dictionary = GPointer<ModelDictionary> CharacterModels::*;

        /// A native record has either a GPU address or an unmodified CPU payload.
        struct Record
        {
            std::uint64_t Key;    ///< Full native key, never a texture ordinal.
            GPointer<void> Model; ///< Stable address for models.
            Bytes Payload;        ///< Private copy required for rig and character data.
        };

        /// @param records Already published list, if present.
        /// @param key Full native key.
        /// @return True if the earlier contributor already supplies a valid matching resource.
        bool Contains(GPointer<ModelDictionary> records, std::uint64_t key)
        {
            if (!records || !records->Entries)
                return false;
            for (const auto& entry : std::span(records->Entries.Get(), records->Count))
                if (entry.ID() == key && entry.Object)
                    return true;
            return false;
        }

        /// Edits to a single unit dictionary. BLACK searches the unit's models directly,
        /// whereas a type or animation can also be satisfied by the level.
        struct Changes
        {
            Dictionary Target;            ///< Which dictionary to extend.
            std::vector<Record> Add = {}; ///< Missing keys in request order.

            /// @param unit Incoming character dictionaries.
            /// @param shared Optional shared level.
            /// @param key Name to look up.
            /// @return Whether an earlier entry already supplies it.
            bool Has(const CharacterModels& unit, const CharacterModels* shared, std::uint64_t key) const
            {
                return Contains(unit.*Target, key) || (shared && Contains((*shared).*Target, key)) ||
                       std::ranges::contains(Add, key, &Record::Key);
            }
        };

        /// @param library Runtime cache.
        /// @param source Disc coordinates of the cast to load.
        /// @return Stable, verified set or null, leaving a failed load retryable.
        const CharacterSet* Open(Library& library, Source source)
        {
            if (const auto known = library.find(source); known != library.end())
                return &known->second;
            CharacterSet set;
            if (!set.Load(source))
                return nullptr;
            return &library.emplace(source, std::move(set)).first->second;
        }

        /// @param bytes Unaligned size.
        /// @return Next 128-byte boundary, as on the disc.
        constexpr std::uint64_t Align(std::uint64_t bytes) noexcept
        {
            constexpr std::uint64_t Mask = 127;
            return (bytes + Mask) & ~Mask;
        }

        /// @param event Loader scope owning the output.
        /// @param originals Original registered dictionaries.
        /// @param additions Pending additions, validated as a group.
        /// @return True once all dictionary references are installed together.
        bool Publish(script::Preparing& event, const CharacterModels& originals, std::span<const Changes> additions)
        {
            std::uint64_t bytes = 0;
            for (const auto& list : additions)
            {
                const auto table = originals.*list.Target;
                if (list.Add.empty())
                    continue;
                if (!table || (table->Count && !table->Entries))
                    return false;
                bytes += Align((table->Count + list.Add.size()) * sizeof(ModelEntry));
                for (const auto& item : list.Add)
                    bytes += Align(item.Payload.size());
            }
            if (bytes > UINT32_MAX)
                return false;
            const auto storage = event.Script.Allocate(static_cast<std::uint32_t>(bytes));
            if (!storage)
                return false;
            auto cursor = storage;
            for (const auto& list : additions)
            {
                if (list.Add.empty())
                    continue;
                const auto table = originals.*list.Target;
                auto merged = *table;
                merged.Entries = cursor.As<ModelEntry>();
                if (merged.Count)
                    std::copy_n(table->Entries.Get(), merged.Count, merged.Entries.Get());
                cursor = cursor + Align((merged.Count + list.Add.size()) * sizeof(ModelEntry));
                for (const auto& item : list.Add)
                {
                    auto& entry = *std::construct_at((merged.Entries + merged.Count++).Get());
                    entry.Key = { static_cast<std::uint32_t>(item.Key), static_cast<std::uint32_t>(item.Key >> 32) };
                    entry.Object = item.Model;
                    if (!item.Payload.empty())
                    {
                        std::memcpy(cursor.Get(), item.Payload.data(), item.Payload.size());
                        entry.Object = cursor.As<void>();
                        cursor = cursor + Align(item.Payload.size());
                    }
                }
                // BLACK registered the original Models header during relocation. 0x1C59AA
                // resolves shields and masks through that registration, even after a restart.
                // Keep its identity and arena membership. Only the entries move.
                table->Entries = merged.Entries;
                table->Count = merged.Count;
            }
            return true;
        }
    }

    bool ImportCharacters(std::map<Source, CharacterSet>& library, script::Preparing& event, Source source, std::span<const std::uint32_t> types)
    {
        if (!event.Slot.Stage || !event.Slot.Stage->Models || !CharacterModels::TypeKeys || !World::Current || !World::Get())
            return false;
        const auto level = World::Get()->GunSounds;
        const auto shared = level ? level->Characters.Get() : nullptr;
        const auto& original = *event.Slot.Stage->Models;
        std::array tables = {
            Changes{ &CharacterModels::Types },
            Changes{ &CharacterModels::Models },
            Changes{ &CharacterModels::Animations },
            Changes{ &CharacterModels::Clips },
            Changes{ &CharacterModels::Skeletons },
        };
        auto& [bodies, models, sets, clips, rigs] = tables;
        for (const auto type : types)
        {
            if (type >= CharacterModels::TypeCount)
                return false;
            const auto key = CharacterModels::TypeKeys[type];
            if (bodies.Has(original, shared, key))
                continue;
            const auto* cast = Open(library, source);
            if (!cast)
                return false;
            const auto record = cast->Data.Types.find(key);
            if (record == cast->Data.Types.end())
                return false;
            const auto mesh = [&](std::uint64_t name)
            {
                if (models.Has(original, nullptr, name))
                    return true;
                const auto object = cast->Models.Find(name);
                if (!object)
                    return false;
                models.Add.push_back({ name, object, {} });
                return true;
            };
            CharacterAppearance body;
            if (!FileView(record->second).Read(0, body) || !mesh(body.Mesh))
                return false;
            for (std::size_t i = 0; i < body.Count; ++i)
                if (!mesh(body.Attachments[i].Mesh))
                    return false;
            bodies.Add.push_back({ key, nullptr, record->second });
            if (sets.Has(original, shared, body.Animation))
                continue;
            // A unit can use its own level's shared controller without storing a copy.
            const auto* actions = cast;
            if (source.Unit && !cast->Data.Animations.contains(body.Animation))
                actions = Open(library, { source.Level, source.Stage });
            if (!actions)
                return false;
            const auto animation = actions->Data.Animations.find(body.Animation);
            if (animation == actions->Data.Animations.end())
                return false;
            CharacterAnimation set;
            if (!FileView(animation->second).Read(0, set))
                return false;
            sets.Add.push_back({ body.Animation, nullptr, animation->second });
            const auto require = [&](Changes& pending, const CharacterData::Records& records, std::uint64_t name)
            {
                if (pending.Has(original, shared, name))
                    return true;
                const auto found = records.find(name);
                if (found == records.end())
                    return false;
                pending.Add.push_back({ name, nullptr, found->second });
                return true;
            };
            if (!require(rigs, actions->Data.Skeletons, set.Skeleton) ||
                (set.Clips && !require(clips, actions->Data.Clips, set.Clips)))
                return false;
        }
        return bodies.Add.empty() || Publish(event, original, tables);
    }
}
