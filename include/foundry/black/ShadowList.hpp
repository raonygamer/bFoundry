#pragma once

#include <foundry/Padding.hpp>
#include <foundry/black/Black.hpp>

#include <array>
#include <cstddef>

namespace black
{
    /// Contact point and receiver identified by the actor's ground probe.
    /// @note USA 0x170140 dispatches by kind, advancing 0x30 bytes per shadow at 0x17052E.
    struct Shadow
    {
        std::array<float, 4> Position; ///< World-space centre.
        std::array<float, 4> Normal;   ///< Plane normal for a receiver outside the static sector tree.
        std::int32_t Unit;             ///< Streaming slot resident number.
        float Opacity;                 ///< Alpha multiplier.
        std::uint8_t Kind;             ///< Values below two use the static collision tree.
        foundry::Padding<7> Unknown29; ///< Alignment before the next entry.
    };

    /// Triangle passed by a sphere query to the callback at USA 0x16C5E0.
    struct ShadowReceiver
    {
        foundry::Padding<16> Unknown0;               ///< Collision metadata.
        std::array<float, 4> Normal;                 ///< Unit surface normal.
        std::array<std::array<float, 4>, 3> Corners; ///< World-space vertices.
    };

    /// Relocated geometry header accessed at USA 0x1701B2.
    struct UnitGeometry
    {
        foundry::Padding<8> Unknown0; ///< Before the sector tree.
        GPointer<const void> Tree;    ///< Spatial index for static triangles.
    };

    /// Contact shadows at display + 0xCB20, passed to USA 0x1700B0 at 0x1EE9F0.
    struct ShadowList
    {
        std::array<Shadow, 8> Items; ///< Active prefix in submission order.
        std::int32_t Count;          ///< Length read at USA 0x17012A.

        /// Visitor returning true to continue traversal at USA 0xD20B3.
        using Visitor = GFunction<bool(GPointer<const ShadowReceiver>, GPointer<const Shadow>)>;
        /// USA 0x16C5E0 accepts two stack arguments and returns AL with a plain ret.
        FOUNDRY_API static Visitor::Resolved Visit;
        /// USA 0xD2260 walks a tree with an aligned sphere, visitor and user data. Ret 0x10 at 0xD256C.
        FOUNDRY_API static GFunction<void(GPointer<const void>, GPointer<const std::array<float, 4>>, Visitor, GPointer<const Shadow>)>::Resolved Query;
        /// USA 0x1700B0 takes the list on the stack and returns with ret 4 at 0x17057A.
        FOUNDRY_API static GFunction<void(GPointer<const ShadowList>)>::Resolved Draw;
        /// Name of the footprint texture passed to Resources::FindTexture at USA 0x1700D9.
        FOUNDRY_API static GPointer<const char>::Resolved TextureName;
    };

    static_assert(sizeof(Shadow) == 0x30 && offsetof(Shadow, Normal) == 0x10 && offsetof(Shadow, Unit) == 0x20 && offsetof(Shadow, Opacity) == 0x24 && offsetof(Shadow, Kind) == 0x28);
    static_assert(offsetof(ShadowList, Count) == 0x180 && offsetof(UnitGeometry, Tree) == 8);
    static_assert(offsetof(ShadowReceiver, Normal) == 0x10 && offsetof(ShadowReceiver, Corners) == 0x20 && sizeof(ShadowReceiver) == 0x50);
}
