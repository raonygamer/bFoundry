#pragma once
#include "preview/render/PreviewRenderer.hpp"
#include <array>

namespace preview
{
    // A place in a level of the disc and the way it is looked at.
    struct Viewpoint
    {
        int Level;
        std::array<int, 2> Units; // 0 for none
        Camera View;
    };

    inline constexpr float s_Degree = 0.01745329252f;

    constexpr Viewpoint viewpoint(int level, int unit, float x, float y, float z, float yaw)
    {
        return { level, { unit, 0 }, { { x, y, z }, yaw * s_Degree, 0, 66 * s_Degree } };
    }

    // chosen from renders of the disc; Y up, in metres
    inline constexpr Viewpoint s_Viewpoints[]{
        viewpoint(1, 1, -71.4f, 3.6f, 69.6f, 30),     // Treneska, the road
        viewpoint(3, 1, 200.8f, 20.2f, -8.4f, -73),   // the steelworks, as level 03 begins
        viewpoint(4, 3, -288.2f, 27.1f, -16.9f, 0),   // a hall of galleries
        viewpoint(4, 3, -256.4f, 29.4f, 16.0f, 60),   // a tiled washroom
        viewpoint(1, 1, -24.1f, 8.0f, 115.4f, 180),   // Treneska, under a broken roof
        viewpoint(0, 1, -33.4f, -0.8f, 64.6f, 30),    // a colonnade
        viewpoint(4, 1, -168.9f, 20.4f, -91.9f, -30), // a courtyard
        viewpoint(1, 3, -379.0f, 13.0f, -13.4f, 120), // Treneska, the road out
    };
}
