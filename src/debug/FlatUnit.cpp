#include <foundry/debug/FlatUnit.hpp>

#include <foundry/black/UnitFile.hpp>

#include <algorithm>
#include <bit>
#include <cstring>
#include <type_traits>

namespace foundry::debug
{
    namespace
    {
        using namespace black;
        static_assert(std::endian::native == std::endian::little);

        /// @tparam T File record.
        /// @param bytes Serialized file.
        /// @param offset Byte position.
        /// @param value Destination, unchanged on failure.
        /// @return True if the record fits.
        template <typename T>
        bool Read(std::span<const std::byte> bytes, std::size_t offset, T& value) noexcept
        {
            static_assert(std::is_trivially_copyable_v<T>);
            if (offset > bytes.size() || sizeof(T) > bytes.size() - offset)
                return false;
            std::memcpy(&value, bytes.data() + offset, sizeof(T));
            return true;
        }

        /// One compressed leaf. Its four corners are in the cell beginning at (-500, 0, -500).
        struct FloorMesh
        {
            UnitCollision Tree;                                 ///< Offsets relative to Tree.
            CollisionLeaf Leaf;                                 ///< Offsets relative to Leaf.
            std::array<CollisionFace, 2> Faces;                 ///< Opposite windings for two-sided tests.
            std::array<std::array<std::uint16_t, 3>, 4> Points; ///< Unsigned fractions of 1000 metres.
        };

        /// @return Floor in the game's serialized collision format.
        constexpr FloorMesh MakeFloor()
        {
            constexpr auto Extent = static_cast<float>(FlatUnit::Radius);
            constexpr std::uint16_t Reach = (FlatUnit::Radius * 65536 + 999) / 1000;
            constexpr std::uint16_t Low = 32768 - Reach;
            constexpr std::uint16_t High = 32768 + Reach;
            FloorMesh mesh = {};
            mesh.Tree = { { Extent, 1.f, Extent, 0.f }, { -Extent, -1.f, -Extent, 0.f }, 0, offsetof(FloorMesh, Leaf), 1, 0, 1 };
            mesh.Leaf = { sizeof(CollisionLeaf), sizeof(CollisionLeaf) + sizeof(mesh.Faces), sizeof(mesh.Points) + sizeof(mesh.Faces), { -1, 0, -1 }, sizeof(CollisionFace), 2, 4 };
            mesh.Faces = { { { { 0, 2, 1, 3 }, 7 }, { { 0, 1, 2, 3 }, 7 } } };
            mesh.Points = { { { Low, 0, Low }, { High, 0, Low }, { Low, 0, High }, { High, 0, High } } };
            return mesh;
        }

        /// Two manual spawn definitions with no mission actions, events or links.
        struct TestScript
        {
            StageScript Header;                   ///< List sizes and initial state.
            std::array<ScriptRecord, 2> Records;  ///< Soldier and regular.
            std::array<SpawnRecord, 2> Templates; ///< Local copies of unlinked definitions.
        };

        /// @param bytes Source stage.
        /// @param script Position of the original script.
        /// @param result Receives fully resolved, self-contained templates.
        /// @return Whether both supported character definitions were found.
        bool Templates(std::span<const std::byte> bytes, std::size_t script, TestScript& result)
        {
            const auto table = script + result.Header.Records;
            if (table > bytes.size() || result.Header.Count != (bytes.size() - table) / sizeof(ScriptRecord) || table < script + sizeof(StageScript))
                return false;
            std::array<bool, 2> found = {};
            for (std::size_t i = 0; i < result.Header.Count; ++i)
            {
                ScriptRecord record = {};
                const auto offset = table + i * sizeof(record);
                if (!Read(bytes, offset, record))
                    return false;
                if (record.Kind != 3 && record.Kind != 4)
                    continue;
                const std::size_t index = 4 - record.Kind;
                if (found[index])
                    continue;
                const auto payload = static_cast<std::int64_t>(offset) + record.Payload;
                SpawnRecord spawn = {};
                if (payload < static_cast<std::int64_t>(script + sizeof(StageScript)) || static_cast<std::size_t>(payload) + sizeof(spawn) > table || !Read(bytes, static_cast<std::size_t>(payload), spawn))
                    return false;
                if (spawn.LinkCount || spawn.Links)
                    continue;
                spawn.Placement = { 0.f, .1f, 2.f, 180.f };
                record.Payload = static_cast<std::int32_t>(offsetof(TestScript, Templates) + index * sizeof(spawn) - offsetof(TestScript, Records) - index * sizeof(record));
                result.Records[index] = record;
                result.Templates[index] = spawn;
                found[index] = true;
                if (found[0] && found[1])
                    return true;
            }
            return false;
        }
    }

    bool FlatUnit::Geometry(std::span<std::byte> bytes, bool reserve) noexcept
    {
        UnitFile unit = {};
        if (!Read(bytes, 0, unit) || unit.Version != 24 || unit.SectorCount != 31 || unit.PropCount != 256 || unit.EmitterCount != 10 ||
            unit.Collision < sizeof(unit) || unit.Auxiliary < unit.Collision + sizeof(FloorMesh) || unit.Auxiliary > bytes.size() ||
            unit.Props < unit.Auxiliary || unit.Props + unit.PropCount * sizeof(PropPlacement) > bytes.size() ||
            unit.Details < sizeof(unit) || unit.Decorations < sizeof(unit) || unit.Details + sizeof(std::uint32_t) > unit.Collision || unit.Decorations + sizeof(std::uint32_t) > unit.Collision)
            return false;
        constexpr std::array<std::size_t, 2> Models = { 5, 117 };
        std::array<PropPlacement, Models.size() * (Reserve + 1)> props = {};
        for (std::size_t i = 0; i < Models.size(); ++i)
        {
            auto& prop = props[i];
            if (!Read(bytes, unit.Props + Models[i] * sizeof(prop), prop))
                return false;
            prop.Matrix = {};
            for (std::size_t axis = 0; axis < 3; ++axis)
                prop.Matrix[axis][axis] = 1.f;
            prop.Matrix[3] = i ? std::array{ 5.f, .5f, 7.f, 0.f } : std::array{ -5.f, .3f, 7.f, 0.f };
        }
        const auto count = reserve ? props.size() : Models.size();
        for (std::size_t i = Models.size(); i < count; ++i)
        {
            auto& prop = props[i];
            prop = props[i % Models.size()];
            prop.Keys[2] = static_cast<std::uint32_t>(i);
            prop.Keys[3] = ReserveKey;
            prop.Matrix[3][0] = i % 2 ? 9.f : -9.f;
            prop.Matrix[3][2] = 6.f - static_cast<float>(i / Models.size()) * 4.f;
        }
        constexpr auto Floor = MakeFloor();
        std::memset(bytes.data() + unit.Props, 0, unit.PropCount * sizeof(PropPlacement));
        std::memcpy(bytes.data() + unit.Props, props.data(), count * sizeof(PropPlacement));
        std::memcpy(bytes.data() + unit.Collision, &Floor, sizeof(Floor));
        std::memset(bytes.data() + unit.Details, 0, sizeof(std::uint32_t));
        std::memset(bytes.data() + unit.Decorations, 0, sizeof(std::uint32_t));
        unit.SectorCount = 0;
        unit.PropCount = static_cast<std::uint16_t>(count);
        unit.EmitterCount = 0;
        std::memcpy(bytes.data(), &unit, sizeof(unit));
        return true;
    }

    bool FlatUnit::Script(std::span<std::byte> bytes) noexcept
    {
        StageFile file = {};
        TestScript script = {};
        auto& header = script.Header;
        if (!Read(bytes, 0, file) || file.Version != 3 || file.Models < sizeof(file) || file.Models >= file.Script ||
            file.Script + sizeof(script) > bytes.size() || !Read(bytes, file.Script, header) || header.Count != 857 || header.Spawns != 73 ||
            !Templates(bytes, file.Script, script))
            return false;
        header.Count = static_cast<std::uint32_t>(script.Records.size());
        header.Records = offsetof(TestScript, Records);
        header.Unknown8 = {};
        header.Placement = { 0.f, .05f, -4.f, 0.f };
        header.Counts = {};
        header.Spawns = static_cast<std::uint16_t>(script.Templates.size());
        header.OtherCounts = {};
        const auto tail = bytes.subspan(file.Script);
        std::memcpy(tail.data(), &script, sizeof(script));
        std::ranges::fill(tail.subspan(sizeof(script)), std::byte{});
        return true;
    }
}
