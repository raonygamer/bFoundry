#include <foundry/assets/detail/CharacterSet.hpp>
#include <foundry/assets/detail/FileView.hpp>

#include <foundry/black/Sound.hpp>
#include <foundry/black/UnitFile.hpp>

#include <algorithm>
#include <array>

namespace foundry::assets
{
    /// Entry offsets are relative to their own dictionary, not to the package.
    namespace
    {
        using namespace black;
        /// Bounded view into one immutable source file.
        using Bytes = std::span<const std::byte>;

        /// @param data Original character section.
        /// @param offsets Section starts, in arbitrary order.
        /// @param start Selected dictionary.
        /// @return Bytes up to the next dictionary or the end of the section.
        Bytes Section(Bytes data, std::span<const std::uint32_t> offsets, std::uint32_t start)
        {
            auto end = data.size();
            for (const auto next : offsets)
                if (next > start && next < end)
                    end = next;
            if (start < sizeof(CharacterModels) || start >= end || (start & 127u))
                return {};
            return data.subspan(start, end - start);
        }

        /// @param data One clip's complete self-relative data.
        /// @return Whether the relocation walk at 0x17BE88 terminates within the record.
        bool CheckClip(Bytes data)
        {
            const FileView view(data);
            std::uint32_t list;
            if (!view.Read(0, list) || !list || list % 4)
                return false;
            for (std::size_t cursor = list; cursor < data.size(); cursor += 4)
            {
                std::uint32_t item;
                if (!view.Read(cursor, item))
                    return false;
                if (!item)
                    return true;
                std::uint32_t offset;
                if (item >= list || !view.Read(item, offset) || offset >= data.size())
                    return false;
            }
            return false;
        }

        /// @param bytes One dictionary.
        /// @param result Storage for its immutable, unrelocated objects.
        /// @return Whether every object fits and has a distinct key.
        bool ReadRecords(Bytes bytes, CharacterData::Records& result)
        {
            ModelDictionary table;
            const FileView view(bytes);
            if (!view.Read(0, table) || !view.Has<ModelEntry>(table.Entries.GetAddress(), table.Count))
                return false;
            const std::size_t first = table.Entries.GetAddress() + table.Count * sizeof(ModelEntry);
            std::size_t end = bytes.size();
            for (std::size_t i = table.Count; i > 0; --i)
            {
                ModelEntry item;
                if (!view.Read(table.Entries.GetAddress() + (i - 1) * sizeof(item), item))
                    return false;
                const auto begin = item.Object.GetAddress();
                if (begin < first || begin >= end || (begin & 127u) ||
                    !result.try_emplace(item.ID(), bytes.data() + begin, bytes.data() + end).second)
                    return false;
                end = begin;
            }
            return true;
        }

        /// @param bytes Mounted StUnit or StLevel file.
        /// @param unit Whether the enclosing header is a unit header.
        /// @return Character section, excluding script or sound records.
        Bytes Characters(Bytes bytes, bool unit)
        {
            const FileView view(bytes);
            std::uint32_t begin;
            std::uint32_t end;
            if (unit)
            {
                StageFile header;
                if (!view.Read(0, header) || header.Version != 3)
                    return {};
                begin = header.Models;
                end = header.Script;
            }
            else
            {
                GunSoundTable header;
                if (!view.Read(0, header) || header.Version != 10 || !view.Read(sizeof(header), end))
                    return {};
                begin = header.Characters.GetAddress();
            }
            if (!begin || begin >= end || end > bytes.size() || (begin & 127u))
                return {};
            return bytes.subspan(begin, end - begin);
        }
    }

    bool CharacterData::Read(Bytes data)
    {
        CharacterModels header;
        if (!FileView(data).Read(0, header))
            return false;
        const std::array offsets = { header.Textures.GetAddress(), header.Models.GetAddress(), header.Types.GetAddress(),
                                     header.Animations.GetAddress(), header.Clips.GetAddress(), header.Common.GetAddress(), header.Skeletons.GetAddress() };
        CharacterData verified;
        if (!ReadRecords(Section(data, offsets, header.Types.GetAddress()), verified.Types) ||
            !ReadRecords(Section(data, offsets, header.Animations.GetAddress()), verified.Animations) ||
            !ReadRecords(Section(data, offsets, header.Clips.GetAddress()), verified.Clips) ||
            !ReadRecords(Section(data, offsets, header.Skeletons.GetAddress()), verified.Skeletons))
            return false;
        for (const auto& [key, bytes] : verified.Types)
        {
            CharacterAppearance body;
            if (!FileView(bytes).Read(0, body) || !key || !body.Mesh || !body.Animation || body.Count > body.Attachments.size())
                return false;
        }
        for (const auto& [key, bytes] : verified.Animations)
        {
            CharacterAnimation set;
            if (!FileView(bytes).Read(0, set) || !key || !set.Skeleton || bytes.size() <= sizeof(set))
                return false;
        }
        for (const auto& [key, bytes] : verified.Clips)
            if (!key || !CheckClip(bytes))
                return false;
        *this = std::move(verified);
        return true;
    }

    bool CharacterSet::Load(Source source)
    {
        const auto file = source.ReadStage();
        const auto data = Characters(file, source.Unit != 0);
        CharacterModels header;
        if (!FileView(data).Read(0, header) || !Data.Read(data))
            return false;
        // Geometry ends before clips in the stage and unit packages. No animation
        // data is needed in the GPU allocation.
        const auto end = header.Clips.GetAddress();
        return end <= data.size() && Models.Load(data.first(end), header.Textures.GetAddress(), header.Models.GetAddress());
    }
}
