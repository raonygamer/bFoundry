#include <foundry/assets/detail/ArchivePlan.hpp>
#include <foundry/assets/detail/FileView.hpp>

#include <foundry/black/PickupModel.hpp>
#include <foundry/black/UnitFile.hpp>

#include <algorithm>
#include <cstring>
#include <memory>

namespace foundry::assets
{
    /// Models use relative references at several different levels. Check the ranges
    /// read or written by the title before submitting a private package to it.
    namespace
    {
        using namespace black;
        /// Bounded view into one immutable source file.
        using Bytes = std::span<const std::byte>;

        /// @param data Record starting with a compressed or uncompressed collision tree.
        /// @return Whether 0xBE940 can relocate all leaves within this model.
        bool CheckTree(Bytes data)
        {
            const FileView view(data);
            UnitCollision tree;
            if (!view.Read(0, tree) || !view.Has<CollisionLeaf>(tree.Leaves, tree.LeafCount) ||
                (tree.Branches && !view.Has<std::byte>(tree.Branches)))
                return false;
            for (std::size_t i = 0; i < tree.LeafCount; ++i)
            {
                CollisionLeaf leaf;
                const auto start = tree.Leaves + i * sizeof(leaf);
                if (!view.Read(start, leaf) || leaf.Faces >= data.size() - start || leaf.Vertices >= data.size() - start)
                    return false;
            }
            return true;
        }

        /// @param data Record beginning at the vertex buffer header.
        /// @return Whether 0x1605D0 can visit each draw and its index range.
        bool CheckMesh(Bytes data)
        {
            const FileView view(data);
            PickupMesh mesh;
            if (!view.Read(0, mesh) || !view.Has<PickupStrip>(mesh.Draws.GetAddress(), mesh.Count))
                return false;
            if (!mesh.Count)
                return true;
            if (!mesh.Data || !mesh.Draws || !view.Has<std::byte>(mesh.Data))
                return false;
            for (std::size_t i = 0; i < mesh.Count; ++i)
            {
                PickupStrip strip;
                const auto start = mesh.Draws.GetAddress() + i * sizeof(strip);
                if (!view.Read(start, strip) || !strip.Primitive ||
                    !FileView(data.subspan(start)).Has<std::uint16_t>(strip.Indices.GetAddress(), strip.Count))
                    return false;
            }
            return true;
        }

        /// @param bytes Model-relative data.
        /// @param model Geometry header.
        /// @return Whether shader dispatch and all collision references are valid.
        bool CheckRuns(Bytes bytes, const PickupModel& model)
        {
            const FileView view(bytes);
            if (!view.Has<ModelRun>(model.Runs.GetAddress(), model.Count) || !view.Has<PickupMesh>(model.Meshes.GetAddress(), model.Count) ||
                !view.Has<ModelGroup>(model.GroupData.GetAddress(), model.Groups) || !view.Has<std::byte>(model.Materials.GetAddress(), model.MaterialBytes) ||
                !view.Has<std::uint32_t>(model.Links.GetAddress(), model.LinkCount))
                return false;
            for (std::size_t i = 0; i < model.Groups; ++i)
            {
                ModelGroup group;
                if (!view.Read(model.GroupData.GetAddress() + i * sizeof(group), group) || group.Collision >= bytes.size() ||
                    (group.Collision && !CheckTree(bytes.subspan(group.Collision))))
                    return false;
            }
            for (std::size_t i = 0; i < model.Count; ++i)
            {
                ModelRun run;
                if (!view.Read(model.Runs.GetAddress() + i * sizeof(run), run) || run.Offset < 0 ||
                    !CheckMesh(bytes.subspan(model.Meshes.GetAddress() + i * sizeof(PickupMesh))))
                    return false;
                const FileView table(bytes.subspan(model.Materials.GetAddress(), model.MaterialBytes));
                PickupMaterial material;
                const auto offset = static_cast<std::size_t>(run.Offset);
                if (!table.Read(offset, material) || material.Diffuse.GetAddress() > model.TextureCount)
                    return false;
                // One normal and one diffuse for type 1, skinned lighting data for type 5.
                // Types 0, 2, 4 and 10 have an eight-byte record, sometimes untextured.
                switch (material.Type)
                {
                case 1: {
                    std::uint32_t second;
                    if (!table.Read(offset + sizeof(material), second) || second > model.TextureCount)
                        return false;
                    break;
                }
                case 5:
                    if (!table.Has<std::byte>(offset, 28))
                        return false;
                    break;
                case 0:
                case 2:
                case 4:
                case 10:
                    break;
                default:
                    return false;
                }
            }
            return true;
        }

        /// @param bytes Image including additional surfaces, relative to its header.
        /// @return Its full name, or empty for an invalid resource.
        std::string_view CheckTexture(Bytes bytes)
        {
            const FileView view(bytes);
            PickupTexture texture;
            if (!view.Read(0, texture) || !texture.Header.Data || !view.Has<std::byte>(texture.Header.Data) ||
                texture.SurfaceCount > texture.Surfaces.size())
                return {};
            for (std::size_t i = 0; i < texture.SurfaceCount; ++i)
            {
                host::d3d::layout::Texture image;
                if (!view.Read(texture.Surfaces[i], image) || !view.Has<std::byte>(image.Data))
                    return {};
            }
            return view.Name(offsetof(PickupTexture, Name), texture.Name.size());
        }

        /// @param bytes File starting at the dictionary.
        /// @param table Dictionary header.
        /// @return Whether entries and the empty-table case fit this section.
        bool Header(Bytes bytes, ModelDictionary& table)
        {
            const FileView view(bytes);
            return view.Read(0, table) && table.Entries.GetAddress() >= sizeof(table) &&
                   view.Has<ModelEntry>(table.Entries.GetAddress(), table.Count);
        }

        /// @param bytes Original section.
        /// @param table Dictionary header.
        /// @param records Receives self-contained object ranges in source order.
        /// @return Whether all objects have non-overlapping ranges after the entries.
        bool Split(Bytes bytes, ModelDictionary& table, std::vector<ArchiveRecord>& records)
        {
            if (!Header(bytes, table))
                return false;
            const FileView view(bytes);
            const auto start = table.Entries.GetAddress();
            const auto first = start + sizeof(ModelEntry) * table.Count;
            records.resize(table.Count);
            auto end = bytes.size();
            for (std::size_t i = table.Count; i > 0; --i)
            {
                auto& record = records[i - 1];
                if (!view.Read(start + (i - 1) * sizeof(ModelEntry), record.Entry))
                    return false;
                const auto offset = record.Entry.Object.GetAddress();
                if (offset < first || offset >= end)
                    return false;
                record.Bytes = bytes.subspan(offset, end - offset);
                end = offset;
            }
            return true;
        }

        /// @param geometry Selected object.
        /// @param textures All source images. Selected images get their original names.
        /// @return Whether the native model can resolve every full texture name.
        bool Select(Bytes geometry, std::vector<ArchiveRecord>& textures)
        {
            const FileView view(geometry);
            PickupModel model;
            if (!view.Read(0, model) || !model.Count || !model.Meshes || !model.Runs || !model.Materials ||
                !view.Has<std::uint32_t>(model.TextureNames.GetAddress(), model.TextureCount) || !CheckRuns(geometry, model))
                return false;
            for (std::size_t i = 0; i < model.TextureCount; ++i)
            {
                std::uint32_t offset;
                if (!view.Read(model.TextureNames.GetAddress() + i * sizeof(offset), offset))
                    return false;
                const auto name = view.Name(offset, sizeof(PickupTexture::Name));
                if (name.empty())
                    return false;
                const auto found = std::ranges::find_if(textures, [name](const ArchiveRecord& image)
                {
                    return ArchivePlan::Equal(name, FileView(image.Bytes).Name(offsetof(PickupTexture, Name), sizeof(PickupTexture::Name)));
                });
                if (found == textures.end())
                    return false;
                if (found->Name.empty())
                {
                    found->Name = CheckTexture(found->Bytes);
                    if (found->Name.empty())
                        return false;
                }
            }
            return true;
        }

        /// @param offset End of the preceding record.
        /// @return First GPU-aligned byte after that record.
        constexpr std::uint64_t Align(std::uint64_t offset) noexcept
        {
            constexpr std::uint64_t Mask = 127;
            return (offset + Mask) & ~Mask;
        }
    }

    bool ArchivePlan::Equal(std::string_view left, std::string_view right) noexcept
    {
        const auto fold = [](char letter)
        {
            return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter + ('a' - 'A')) : letter;
        };
        return left.size() == right.size() && std::ranges::equal(left, right, {}, fold, fold);
    }

    bool ArchivePlan::Contains(Bytes file, std::uint32_t geometry, std::uint64_t key)
    {
        ModelDictionary table;
        if (geometry >= file.size() || !Header(file.subspan(geometry), table))
            return false;
        const FileView view(file.subspan(geometry));
        for (std::size_t i = 0; i < table.Count; ++i)
        {
            ModelEntry item;
            if (view.Read(table.Entries.GetAddress() + i * sizeof(item), item) && item.ID() == key)
                return true;
        }
        return false;
    }

    bool ArchivePlan::Prepare(Bytes file, std::uint32_t textures, std::uint32_t geometry, std::span<const std::uint64_t> keys)
    {
        size = 0;
        images.clear();
        models.clear();
        if (file.size() > UINT32_MAX || geometry == textures || textures >= file.size() || geometry >= file.size())
            return false;
        const auto section = [file](std::uint32_t start, std::uint32_t other)
        {
            return file.subspan(start, start < other ? other - start : file.size() - start);
        };
        if (!Split(section(geometry, textures), mesh, models) || !Split(section(textures, geometry), map, images))
            return false;
        if (!keys.empty())
        {
            std::erase_if(models, [keys](const ArchiveRecord& item)
            {
                return !std::ranges::contains(keys, item.Entry.ID());
            });
            for (const auto key : keys)
                if (!std::ranges::contains(models, key, [](const ArchiveRecord& item)
                {
                    return item.Entry.ID();
                }))
                    return false;
        }
        if (models.empty())
            return false;
        for (const auto& item : models)
            if (!Select(item.Bytes, images))
                return false;
        std::erase_if(images, [](const ArchiveRecord& item)
        {
            return item.Name.empty();
        });
        auto cursor = Align(sizeof(ModelBundle) + 2 * sizeof(ModelDictionary) + (images.size() + models.size()) * sizeof(ModelEntry));
        for (auto* records : { &images, &models })
        {
            for (auto& item : *records)
            {
                if (cursor > UINT32_MAX)
                    return false;
                item.Destination = static_cast<std::uint32_t>(cursor);
                cursor = Align(cursor + item.Bytes.size());
            }
        }
        if (cursor > UINT32_MAX)
            return false;
        size = static_cast<std::uint32_t>(cursor);
        return true;
    }

    bool ArchivePlan::Bound(GPointer<const std::byte> block) const noexcept
    {
        if (!size || !block)
            return false;
        for (const auto& record : models)
        {
            const FileView source(record.Bytes);
            const FileView loaded({ (block + record.Destination).Get(), record.Bytes.size() });
            PickupModel model;
            if (!source.Read(0, model))
                return false;
            for (std::size_t i = 0; i < model.Count; ++i)
            {
                ModelRun run;
                if (!source.Read(model.Runs.GetAddress() + i * sizeof(run), run) || run.Offset < 0)
                    return false;
                const auto offset = model.Materials.GetAddress() + static_cast<std::uint32_t>(run.Offset);
                std::uint8_t type;
                if (!source.Read(offset, type))
                    return false;
                const unsigned layers = type == 1 ? 2 : 1;
                for (unsigned layer = 1; layer <= layers; ++layer)
                {
                    const auto slot = offset + layer * sizeof(std::uint32_t);
                    std::uint32_t ordinal;
                    if (!source.Read(slot, ordinal))
                        return false;
                    if (!ordinal)
                        continue;
                    std::uint32_t name;
                    std::uint32_t bound;
                    if (!source.Read(model.TextureNames.GetAddress() + (ordinal - 1) * sizeof(name), name) ||
                        !loaded.Read(slot, bound))
                        return false;
                    const auto expected = source.Name(name, sizeof(PickupTexture::Name));
                    if (std::ranges::none_of(images, [&](const auto& image)
                    {
                        return block.GetAddress() + image.Destination == bound && Equal(expected, image.Name);
                    }))
                        return false;
                }
            }
        }
        return true;
    }

    ModelBundle& ArchivePlan::Copy(GPointer<std::byte> block) const
    {
        const auto result = block.As<ModelBundle>();
        result->Textures = (result + 1).As<ModelDictionary>();
        result->Geometry = result->Textures + 1;
        auto next = (result->Geometry + 1).As<ModelEntry>();
        const auto write = [&](GPointer<ModelDictionary> dictionary, const ModelDictionary& header, const auto& records, bool relative)
        {
            std::construct_at(dictionary.Get(), header);
            dictionary->Count = static_cast<std::uint32_t>(records.size());
            const auto origin = relative ? dictionary.GetAddress() : 0u;
            dictionary->Entries = GPointer<ModelEntry>(next.GetAddress() - origin);
            for (const auto& item : records)
            {
                const auto object = block + item.Destination;
                std::memcpy(object.Get(), item.Bytes.data(), item.Bytes.size());
                std::construct_at(next.Get(), item.Entry);
                next->Object = GPointer<void>(object.GetAddress() - origin);
                next = next + 1;
            }
        };
        write(result->Textures, map, images, false);
        // 0x14B50 starts by adding the dictionary base to the table and every entry.
        write(result->Geometry, mesh, models, true);
        return *result;
    }
}
