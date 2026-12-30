#pragma once

#include <foundry/black/Physics.hpp>

namespace black
{
    /// Projection inputs shared by the narrow phase shape pairs.
    /// @note USA 0x71780 reads the face count, 0x717EB the number of edge directions.
    ///       At 0x71C44 the final candidate is the difference between the two centres.
    struct CollisionAxes
    {
        Vector4 Centre;                 ///< Shape origin in the contact frame.
        std::array<Vector4, 3> Normals; ///< Face normals.
        std::array<Vector4, 3> Edges;   ///< Segment or box axes from 0x71827.
        Padding<0x18> Unknown70;        ///< Extents and shape properties.
        std::int32_t FaceCount;         ///< Usable face normals.
        std::int32_t EdgeCount;         ///< Usable edge directions.
    };

    static_assert(offsetof(CollisionAxes, Edges) == 0x40 && offsetof(CollisionAxes, FaceCount) == 0x88 && offsetof(CollisionAxes, EdgeCount) == 0x8C);
}
