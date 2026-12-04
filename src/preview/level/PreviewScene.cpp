#include "PreviewScene.hpp"
#include "UnitLayouts.hpp"
#include "textures/DiscTexture.hpp"
#include <algorithm>
#include <array>
#include <cstring>
#include <optional>

namespace preview
{
    namespace
    {
        constexpr std::uint32_t s_TriangleStrip = 6;
        constexpr std::uint32_t s_AllLevels = 16;
        constexpr std::string_view s_SkyGradient = "gradient";
        constexpr float s_Horizon = 0.766f; // v of the game's sky dome

        // The four bytes after a position hold either a colour or a packed unit normal, which the game lights with
        // state the disc does not have. 11, 11 and 10 bits, signed.
        std::array<float, 3> unpackNormal(std::uint32_t packed)
        {
            const auto part = [packed](int low, int bits)
            {
                const auto value = std::int32_t(packed << (32 - low - bits)) >> (32 - bits);
                return float(value) / float((1 << (bits - 1)) - 1);
            };
            return { part(0, 11), part(11, 11), part(22, 10) };
        }

        bool unitLength(std::uint32_t packed)
        {
            const auto normal = unpackNormal(packed);
            const auto square = normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2];
            return square > 0.94f && square < 1.06f;
        }

        // a grey from above, in place of the game's lighting of a surface that carries only a normal
        std::uint32_t skyLit(std::uint32_t packed)
        {
            const auto level = std::uint32_t(255 * (0.32f + 0.18f * std::max(unpackNormal(packed)[1], 0.f)));
            return 0xFF000000u | level << 16 | level << 8 | level;
        }

        template <class T>
        std::optional<T> readAt(std::span<const std::uint8_t> bytes, std::size_t at)
        {
            if (at > bytes.size() || bytes.size() - at < sizeof(T))
                return std::nullopt;
            T value;
            std::memcpy(&value, bytes.data() + at, sizeof(T));
            return value;
        }

        // where each part of a vertex lies, for the material classes drawn
        struct VertexShape
        {
            std::uint32_t Stride;
            std::int32_t Colour, UV, LightUV;       // -1 without one
            std::uint32_t ColourSlot, LightmapSlot; // in the material; 0 without one
        };

        std::optional<VertexShape> shapeOf(std::uint8_t materialClass)
        {
            namespace material = layouts::material;
            switch (materialClass)
            {
            case material::Lit:
                return VertexShape{ 28, -1, 12, 20, 8, 4 };
            case material::LitReflective:
                return VertexShape{ 36, -1, 20, 28, 8, 4 };
            case material::Plain:
            case material::PlainBlended:
            case material::Detail:
            case material::Decal:
                return VertexShape{ 24, 12, 16, -1, 4, 0 };
            default:
                return std::nullopt;
            }
        }
    }

    bool PreviewScene::addUnit(std::span<const std::uint8_t> unit)
    {
        const auto header = readAt<layouts::UnitHeader>(unit, 0);
        if (!header)
            return false;
        m_Loaded.clear();
        const auto before = Draws.size();
        for (std::uint32_t i = 0; i < header->ZoneCount; ++i)
        {
            const auto at = std::size_t(header->Zones) + i * sizeof(layouts::Zone);
            const auto zone = readAt<layouts::Zone>(unit, at);
            if (!zone || zone->BatchCount > unit.size() / sizeof(layouts::ZoneBatch))
                break;
            for (std::uint32_t batch = 0; batch < zone->BatchCount; ++batch) addBatch(unit, at, at + zone->Batches + batch * sizeof(layouts::ZoneBatch));
        }
        m_Loaded.clear();
        return Draws.size() != before;
    }

    bool PreviewScene::addBatch(std::span<const std::uint8_t> unit, std::size_t zone, std::size_t at)
    {
        const auto batch = readAt<layouts::ZoneBatch>(unit, at);
        if (!batch)
            return false;
        const auto material = std::size_t(std::int64_t(zone) + batch->Material);
        const auto kind = readAt<std::array<std::uint8_t, 2>>(unit, material);
        const auto shape = kind ? shapeOf((*kind)[0]) : std::nullopt;
        if (!shape)
            return false;
        const auto vertices = at + offsetof(layouts::ZoneBatch, Vertices);
        const auto buffer = readAt<layouts::VertexBatch>(unit, vertices);
        if (!buffer || buffer->Stride != shape->Stride || buffer->DrawCount > unit.size() / sizeof(layouts::DrawRecord))
            return false;

        // the records name vertices of one buffer, whose length only their indices tell
        std::vector<std::pair<std::size_t, std::uint16_t>> strips; // offset and count of the indices
        std::uint32_t count = 0;
        for (std::uint32_t i = 0; i < buffer->DrawCount; ++i)
        {
            const auto record = vertices + buffer->Draws + i * sizeof(layouts::DrawRecord);
            const auto draw = readAt<layouts::DrawRecord>(unit, record);
            if (!draw || draw->Primitive != s_TriangleStrip || draw->IndexCount < 3)
                continue;
            const auto indices = record + draw->Indices;
            if (indices > unit.size() || unit.size() - indices < draw->IndexCount * 2u)
                continue;
            for (std::uint32_t n = 0; n < draw->IndexCount; ++n) count = std::max(count, std::uint32_t(*readAt<std::uint16_t>(unit, indices + n * 2)) + 1);
            strips.emplace_back(indices, draw->IndexCount);
        }
        const auto data = vertices + buffer->Data;
        if (strips.empty() || data > unit.size() || (unit.size() - data) / shape->Stride < count)
            return false;

        const auto slot = [&](std::uint32_t offset) -> std::int32_t
        {
            const auto relative = offset ? readAt<std::int32_t>(unit, material + offset) : std::nullopt;
            return relative ? texture(unit, std::size_t(std::int64_t(material) + *relative)) : -1;
        };
        SceneDraw draw{};
        draw.BaseVertex = std::int32_t(Vertices.size());
        draw.Colour = slot(shape->ColourSlot);
        draw.Lightmap = slot(shape->LightmapSlot);
        // a surface that names no texture of this unit would show as a white slab
        if (draw.Colour < 0)
            return false;
        const auto flags = (*kind)[1];
        draw.Surface = flags & layouts::material::Blended  ? SceneDraw::Kind::Blended
                       : flags & layouts::material::CutOut ? SceneDraw::Kind::CutOut
                                                           : SceneDraw::Kind::Opaque;
        Vertices.reserve(Vertices.size() + count);
        for (std::uint32_t i = 0; i < count; ++i)
        {
            const auto* from = unit.data() + data + std::size_t(i) * shape->Stride;
            SceneVertex vertex{};
            vertex.Colour = ~0u;
            std::memcpy(vertex.Position, from, sizeof(vertex.Position));
            std::memcpy(vertex.UV, from + shape->UV, sizeof(vertex.UV));
            if (shape->LightUV >= 0)
                std::memcpy(vertex.LightUV, from + shape->LightUV, sizeof(vertex.LightUV));
            if (shape->Colour >= 0)
                std::memcpy(&vertex.Colour, from + shape->Colour, sizeof(vertex.Colour));
            Vertices.push_back(vertex);
        }
        if (shape->Colour >= 0 && std::all_of(Vertices.begin() + draw.BaseVertex, Vertices.end(), [](const SceneVertex& vertex)
        {
            return unitLength(vertex.Colour);
        }))
            for (auto vertex = Vertices.begin() + draw.BaseVertex; vertex != Vertices.end(); ++vertex) vertex->Colour = skyLit(vertex->Colour);
        for (const auto& [offset, length] : strips)
        {
            draw.FirstIndex = std::uint32_t(Indices.size());
            draw.IndexCount = length;
            Indices.resize(Indices.size() + length);
            std::memcpy(Indices.data() + draw.FirstIndex, unit.data() + offset, length * 2u);
            Draws.push_back(draw);
        }
        return true;
    }

    std::int32_t PreviewScene::texture(std::span<const std::uint8_t> container, std::size_t at)
    {
        const auto [found, added] = m_Loaded.try_emplace(at, -1);
        if (!added)
            return found->second;
        textures::Image image;
        const auto header = textures::discTextureAt(container, at);
        if (header && textures::readDiscTexture(container, *header, s_AllLevels, image))
        {
            found->second = std::int32_t(Textures.size());
            Textures.push_back(std::move(image));
            // the key the renderer gives the same texture when the game draws it
            const auto palette = textures::discPalette(container, *header);
            const blackout::GuestTexture guest{ header->Format, header->Width, header->Height, header->Levels, container.data() + header->Data, header->DataBytes,
                                                header->Palette ? palette.data() : nullptr };
            Identities.push_back({ blackout::textureKey(guest), header->Width, header->Height, header->Levels, header->Format, header->Palette != 0 });
        }
        return found->second;
    }

    bool PreviewScene::addSky(std::span<const std::uint8_t> levelData)
    {
        for (std::size_t at = 0; at < levelData.size(); at += 4)
        {
            const auto header = textures::discTextureAt(levelData, at);
            if (!header || header->Name != s_SkyGradient)
                continue;
            m_Loaded.clear();
            Sky = texture(levelData, at);
            m_Loaded.clear();
            textures::Image gradient;
            if (Sky >= 0 && textures::readDiscTexture(levelData, *header, 1, gradient) && gradient.decode())
            {
                const auto image = gradient.view();
                const auto& level = image.Levels[0];
                const auto* row = level.Data + std::size_t(std::uint32_t(s_Horizon * float(level.Rows - 1))) * level.Pitch;
                for (std::uint32_t x = 0; x < image.Width; ++x)
                    for (int channel = 0; channel < 3; ++channel) Haze[channel] += float(row[x * 4 + 2 - channel]) / (255.f * float(image.Width));
            }
            return Sky >= 0;
        }
        return false;
    }
}
