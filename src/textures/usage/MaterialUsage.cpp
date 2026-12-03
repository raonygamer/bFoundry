#include "MaterialUsage.hpp"
#include "DiscLayouts.hpp"
#include "MaterialClasses.hpp"
#include <algorithm>
#include <blackout/Textures.hpp>
#include <cstring>
#include <optional>

namespace textures
{
    namespace
    {
        constexpr std::uint32_t s_MaximumEntries = 4096;
        constexpr std::size_t s_NameSize = 0x20;

        std::string lower(std::string_view text)
        {
            std::string result(text);
            std::ranges::transform(result, result.begin(), [](char c)
            {
                return c >= 'A' && c <= 'Z' ? char(c + 32) : c;
            });
            return result;
        }
    }

    // One container while its materials are read. Offsets come from the disc, so every access is checked.
    class MaterialUsage::Container
    {
    public:
        Container(MaterialUsage& usage, std::span<const std::uint8_t> bytes, std::span<const Texture> textures) :
            m_Usage(usage),
            m_Bytes(bytes)
        {
            for (const auto& texture : textures)
            {
                m_Offsets.emplace(texture.Offset, texture.Key);
                m_Names[lower(texture.Name)].push_back(texture.Key);
            }
        }

        template <class T>
        std::optional<T> read(std::uint64_t at) const
        {
            if (at > m_Bytes.size() || m_Bytes.size() - at < sizeof(T))
                return std::nullopt;
            T value;
            std::memcpy(&value, m_Bytes.data() + at, sizeof(T));
            return value;
        }

        void unit()
        {
            const auto header = read<layouts::UnitHeader>(0);
            if (!header)
                return;
            if (header->Models)
                models(header->Models);
            if (header->Zones)
                for (std::uint32_t i = 0; i < header->ZoneCount; ++i) zone(header->Zones + std::uint64_t(i) * sizeof(layouts::Zone));
            if (const auto scatter = read<layouts::Scatter>(header->Scatter); header->Scatter && scatter && scatter->Name)
                named(text(std::uint64_t(header->Scatter) + scatter->Name), blackout::TextureRole::Colour);
        }

        void stageBlock(std::uint64_t at)
        {
            if (const auto block = read<layouts::StageBlock>(at); block && block->Models)
                models(at + block->Models);
        }

        void models(std::uint64_t at)
        {
            const auto dictionary = read<layouts::Dictionary>(at);
            if (!dictionary || dictionary->Count > s_MaximumEntries)
                return;
            for (std::uint32_t i = 0; i < dictionary->Count; ++i)
                if (const auto entry = read<layouts::DictionaryEntry>(at + dictionary->Entries + std::uint64_t(i) * sizeof(layouts::DictionaryEntry)))
                    model(at + entry->Value);
        }

    private:
        std::string text(std::uint64_t at) const
        {
            if (at >= m_Bytes.size())
                return {};
            const auto* start = reinterpret_cast<const char*>(m_Bytes.data() + at);
            return { start, strnlen(start, std::min<std::size_t>(m_Bytes.size() - at, s_NameSize)) };
        }

        // the textures of this container by that name, or else every texture of the disc called that
        void named(std::string_view name, std::uint32_t roles)
        {
            if (name.empty())
                return;
            const auto key = lower(name);
            if (const auto found = m_Names.find(key); found != m_Names.end())
                for (const auto texture : found->second) m_Usage.m_Roles[texture] |= roles;
            else
                m_Usage.m_Elsewhere[key] |= roles;
        }

        void model(std::uint64_t at)
        {
            const auto model = read<layouts::Model>(at);
            if (!model || model->PartCount > s_MaximumEntries || model->NameCount > s_MaximumEntries)
                return;
            for (std::uint32_t i = 0; i < model->PartCount; ++i)
            {
                const auto part = read<layouts::ModelPart>(at + model->Parts + std::uint64_t(i) * sizeof(layouts::ModelPart));
                if (!part)
                    return;
                const auto material = at + model->Materials + part->Material;
                const auto index = read<std::uint8_t>(material);
                if (!index)
                    continue;
                const auto kind = materialClass(*index);
                for (const auto& slot : kind.Slots)
                {
                    const auto number = read<std::uint32_t>(material + slot.Offset);
                    if (!number || !*number || *number > model->NameCount)
                        continue;
                    if (const auto name = read<std::uint32_t>(at + model->Names + std::uint64_t(*number - 1) * 4); name && *name)
                        named(text(at + *name), slot.Roles);
                }
                named(kind.Reflection, blackout::TextureRole::Reflection);
            }
        }

        void zone(std::uint64_t at)
        {
            const auto zone = read<layouts::Zone>(at);
            if (!zone || !zone->Batches || zone->BatchCount > s_MaximumEntries * 16)
                return;
            // batch offsets are signed: sections before the zone are reached too
            const auto batches = at + static_cast<std::int32_t>(zone->Batches);
            for (std::uint32_t i = 0; i < zone->BatchCount; ++i)
            {
                const auto batch = read<layouts::ZoneBatch>(batches + std::uint64_t(i) * sizeof(layouts::ZoneBatch));
                if (!batch)
                    return;
                const auto material = at + batch->Material;
                const auto index = read<std::uint8_t>(material);
                if (!index)
                    continue;
                const auto kind = materialClass(*index);
                for (const auto& slot : kind.Slots)
                {
                    const auto offset = read<std::int32_t>(material + slot.Offset);
                    if (!offset || !*offset)
                        continue;
                    if (const auto found = m_Offsets.find(material + *offset); found != m_Offsets.end())
                        m_Usage.m_Roles[found->second] |= slot.Roles;
                }
                named(kind.Reflection, blackout::TextureRole::Reflection);
            }
        }

        MaterialUsage& m_Usage;
        std::span<const std::uint8_t> m_Bytes;
        std::unordered_map<std::uint64_t, std::uint64_t> m_Offsets;
        std::unordered_map<std::string, std::vector<std::uint64_t>> m_Names;
    };

    void MaterialUsage::add(std::string_view path, std::span<const std::uint8_t> bytes, std::span<const Texture> textures)
    {
        for (const auto& texture : textures) m_Names[lower(texture.Name)].push_back(texture.Key);
        const auto file = lower(path.substr(path.rfind('/') + 1));
        Container container(*this, bytes, textures);
        if (file.ends_with(".db"))
            container.stageBlock(0);
        else if (file.starts_with("unit_"))
            container.unit();
        else if (file.starts_with("stunit"))
        {
            if (const auto header = container.read<layouts::StageUnitHeader>(0))
                container.stageBlock(header->Block);
        }
        else if (file == "stlevel.bin")
        {
            if (const auto header = container.read<layouts::StageLevelHeader>(0))
            {
                if (header->Models)
                    container.models(header->Models);
                if (header->Block)
                    container.stageBlock(header->Block);
            }
        }
        else if (file.starts_with("guns"))
        {
            if (const auto header = container.read<layouts::GunsHeader>(0); header && header->Models)
                container.models(header->Models);
        }
        else if (file == "leveldat.bin")
        {
            if (const auto header = container.read<layouts::LevelDataHeader>(0); header && header->Models)
                container.models(header->Models);
        }
    }

    std::unordered_map<std::uint64_t, std::uint32_t> MaterialUsage::resolve() const
    {
        auto roles = m_Roles;
        for (const auto& [name, used] : m_Elsewhere)
            if (const auto found = m_Names.find(name); found != m_Names.end())
                for (const auto texture : found->second) roles[texture] |= used;
        return roles;
    }
}
