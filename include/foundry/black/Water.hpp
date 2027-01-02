#pragma once

#include <foundry/black/DrawMesh.hpp>

namespace black
{
    /// The water plane and its reflected camera at USA 0x178D00.
    struct Water
    {
        /// Indexed surface meshes drawn in order by USA 0x175F16.
        std::array<GPointer<const DrawMesh>, 16> Meshes;
        std::int32_t Count;                ///< Meshes in use.
        Padding<0x134 - 0x44> Unknown44;   ///< Camera and animated texture sequence owned by the title.
        std::array<std::uint32_t, 3> Tint; ///< RGB for the reflected sky at USA 0x1790A0.
        float Intensity;                   ///< Light gain selected at USA 0x17918E.
    };

    static_assert(offsetof(Water, Count) == 0x40 && offsetof(Water, Tint) == 0x134 && offsetof(Water, Intensity) == 0x140);
}
