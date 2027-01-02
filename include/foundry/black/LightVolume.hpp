#pragma once

#include <foundry/black/DrawMesh.hpp>

namespace black
{
    /// Material kind ten, with the declaration passed to USA 0x1784FB.
    struct LightVolumeVertex
    {
        std::array<float, 3> Position; ///< Local vertex.
        std::uint32_t Normal;          ///< Signed 11/11/10 components.
        std::uint32_t Tint;            ///< BGRA tint and coverage.
        std::array<float, 2> UV;       ///< Unused by the program at USA 0x2A8500.
    };

    /// Per-strip colours selected at USA 0x16E850.
    struct LightVolume
    {
        Padding<0x10> Unknown0;    ///< Before the first colour.
        std::array<float, 4> Face; ///< Looking along the normal.
        std::array<float, 4> Edge; ///< Grazing angle.
        float Range;               ///< Inverse-distance scaling begins here.

        /// USA 0x178CC4 passes the target scope in EDI and the particle targets in EDX.
        /// The only scene list in that scope is Display::SceneLists[3] at 0x178C2E. Plain ret at 0x178C76.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EDI, GPointer<void>>, InRegister<bjit::guest::Register::EDX, GPointer<void>>)>::Resolved Draw;
    };

    static_assert(sizeof(LightVolumeVertex) == 28 && offsetof(LightVolumeVertex, Normal) == 12 && offsetof(LightVolumeVertex, Tint) == 16);
    static_assert(offsetof(LightVolume, Face) == 0x10 && offsetof(LightVolume, Edge) == 0x20 && offsetof(LightVolume, Range) == 0x30);
}
