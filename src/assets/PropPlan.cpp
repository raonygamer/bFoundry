#include <foundry/assets/detail/PropPlan.hpp>

#include <foundry/assets/detail/FileView.hpp>
#include <foundry/black/Equipment.hpp>
#include <foundry/black/PickupModel.hpp>

#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <limits>
#include <utility>

namespace foundry::assets
{
    /// The unit constructors read the geometry header as a prop and as a renderable model.
    namespace
    {
        using namespace black;

        static_assert(sizeof(PropModel) == sizeof(PickupModel));
        static_assert(offsetof(PropModel, Parts) == offsetof(PickupModel, GroupData));
        static_assert(sizeof(PropPart) == sizeof(ModelGroup));

        /// Per-link tables relocated at 0x1640C8 and 0x1640D4.
        struct FrameTables
        {
            std::uint32_t Transforms; ///< One local transform per non-root component.
            std::uint32_t Parents;    ///< Earlier link index, or -1 at the prop root.
        };

        static_assert(offsetof(PickupModel, Unknown54) == 0x54 && sizeof(FrameTables) == sizeof(PickupModel::Unknown54));

        /// @param file Model-relative disc bytes.
        /// @param mesh Unrelocated model header.
        /// @return Whether component transforms and the dependency walk at 0x1B5F30
        ///         stay inside the model with parents ordered before their children.
        bool CheckFrames(const FileView& file, const PickupModel& mesh)
        {
            if (!mesh.LinkCount)
            {
                return true;
            }
            FrameTables tables;
            if (!file.Read(offsetof(PickupModel, Unknown54), tables) || !tables.Transforms || !tables.Parents || (tables.Transforms & 15u) ||
                !file.Has<decltype(PropPlacement::Matrix)>(tables.Transforms, mesh.LinkCount) || !file.Has<std::int32_t>(tables.Parents, mesh.LinkCount) ||
                !mesh.Links || !file.Has<std::uint32_t>(mesh.Links.GetAddress(), mesh.LinkCount))
            {
                return false;
            }
            // 0x16416D relocates one 24-byte link per non-root component.
            for (std::size_t i = 0; i < mesh.LinkCount; ++i)
            {
                std::int32_t parent = 0;
                std::uint32_t link = 0;
                if (!file.Read(tables.Parents + i * sizeof(parent), parent) || parent < -1 || parent >= static_cast<std::int32_t>(i) ||
                    !file.Read(mesh.Links.GetAddress() + i * sizeof(link), link) || !link || !file.Has<std::byte>(link, 24))
                {
                    return false;
                }
            }
            return true;
        }

        /// @param size Allocation requested through BLACK's arena.
        /// @return Storage through the next 16-byte boundary.
        constexpr std::uint64_t Aligned(std::uint64_t size) noexcept
        {
            return (size + 15) & ~std::uint64_t(15);
        }
    }

    bool PropPlan::Read(std::span<const std::byte> bytes)
    {
        const FileView file(bytes);
        UnitFile header;
        if (!file.Read(0, header) || !header.PropCount || header.Textures < sizeof(UnitFile) || header.Textures >= header.Models ||
            header.Models >= header.Animations || header.Animations > header.Props || header.Models - header.Textures < sizeof(ModelDictionary) ||
            header.Animations - header.Models < sizeof(ModelDictionary) || !file.Has<PropPlacement>(header.Props, header.PropCount))
        {
            return false;
        }
        std::vector<std::uint64_t> keys;
        keys.reserve(header.PropCount);
        for (std::size_t i = 0; i < header.PropCount; ++i)
        {
            PropPlacement placement;
            if (!file.Read(header.Props + i * sizeof(placement), placement))
            {
                return false;
            }
            keys.push_back(placement.Keys[0] | (std::uint64_t(placement.Keys[1]) << 32));
        }
        Header = header;
        Models = std::move(keys);
        return true;
    }

    bool PropPlan::Supports(std::span<const std::byte> bytes)
    {
        const FileView file(bytes);
        const auto finite = [](float value)
        {
            return std::isfinite(value);
        };
        PropModel shape;
        PickupModel mesh;
        if (!file.Read(0, shape) || !file.Read(0, mesh) || !shape.Parts || !shape.Parents ||
            !shape.ComponentCount || shape.StateCount < shape.ComponentCount || shape.ShapeCount > shape.ComponentCount ||
            !finite(shape.Radius) || shape.Radius < 0 || !std::ranges::all_of(shape.Centre, finite) ||
            mesh.LinkCount != shape.ComponentCount - 1u || !CheckFrames(file, mesh) ||
            !mesh.Materials || !mesh.Parameters || !file.Has<std::byte>(mesh.Materials.GetAddress(), mesh.MaterialBytes) ||
            !file.Has<std::byte>(mesh.Parameters.GetAddress(), mesh.ParameterBytes) || !file.Has<PropPart>(shape.Parts.GetAddress(), shape.StateCount) ||
            !file.Has<std::int32_t>(shape.Parents.GetAddress(), shape.ComponentCount))
        {
            return false;
        }
        // 0x1D1920 and 0x15A560 require a root. The unit-specific registrations
        // at 0x1C7359 and 0x1CD55D have no independent counterpart.
        constexpr auto Limit = std::numeric_limits<std::uint8_t>::max();
        std::bitset<Limit> frames;
        std::array<std::int16_t, Limit> next = {};
        for (std::size_t i = 0; i < shape.StateCount; ++i)
        {
            PropPart part;
            if (!file.Read(shape.Parts.GetAddress() + i * sizeof(part), part) ||
                (part.Next != -1 && (part.Next < shape.ComponentCount || part.Next >= shape.StateCount)))
            {
                return false;
            }
            next[i] = part.Next;
            if (i < shape.ComponentCount)
            {
                std::int32_t parent = 0;
                if (!file.Read(shape.Parents.GetAddress() + i * sizeof(parent), parent) || parent < -1 || parent >= static_cast<std::int32_t>(mesh.LinkCount) ||
                    frames[parent + 1] || (parent == -1 && (part.Flags & PropPart::Scripted)) ||
                    (part.Chain && (shape.ComponentCount != 1 || part.States > 1)))
                {
                    return false;
                }
                frames[parent + 1] = true;
            }
        }
        // Damage follows chains beginning at the components. Reject cycles,
        // shared successors and unreachable states before constructing anything.
        std::bitset<Limit> visited;
        for (std::int32_t component = 0; component < shape.ComponentCount; ++component)
        {
            for (auto state = component; state != -1; state = next[state])
            {
                if (visited[state])
                {
                    return false;
                }
                visited[state] = true;
            }
        }
        return visited.count() == shape.StateCount;
    }

    std::uint32_t PropPlan::Storage(GPointer<const PropModel> model) noexcept
    {
        if (!model || !model->Parts || !model->ComponentCount || model->StateCount < model->ComponentCount || model->ShapeCount > model->ComponentCount)
        {
            return 0;
        }
        // Both standalone paths request the one-body, no-joint assembly
        // (0x7B8C0) and the 0x60-byte fixture at 0x1D00D8 or 0x1D1B83.
        constexpr auto Common = sizeof(PropPlacement) + Aligned(0x104) + 0x60;
        if (model->IsCompact())
        {
            return Common + sizeof(CompactProp);
        }
        const auto mesh = model.As<const PickupModel>();
        const auto components = model->ComponentCount;
        if (mesh->LinkCount > components)
        {
            return 0;
        }
        // 0x1D1803..0x1D1903 allocate two frame tables and five component arrays.
        auto bytes = Common + sizeof(CompoundProp) + 2 * mesh->LinkCount * sizeof(PropPlacement::Matrix);
        bytes += Aligned(components * sizeof(CompoundProp::Component)) + Aligned(components * 4) + Aligned(components * 6) + Aligned(components * 2) + Aligned(model->ShapeCount * 2);
        // Private copies of the material and surface parameters, then per-state
        // storage at 0x1D19E3..0x1D1A3E.
        bytes += Aligned(mesh->MaterialBytes) + Aligned(mesh->ParameterBytes) + model->StateCount * 0x60;
        // The independent collision tree at 0x6FF10 has a 0x40-byte header
        // followed by 0x60 per leaf, counted at 0x1B5F60.
        bytes += 0x40;
        for (std::size_t i = 0; i < model->ShapeCount; ++i)
        {
            bytes += 0x60 * std::max(1u, unsigned(model->Parts[i].States));
        }
        return bytes <= std::numeric_limits<std::uint32_t>::max() ? static_cast<std::uint32_t>(bytes) : 0;
    }
}
