#pragma once
#include <algorithm>
#include <cmath>

namespace blackout
{
    struct PresentationArea
    {
        float Left, Top, Width, Height;

        static PresentationArea fit(float width, float height, float aspect)
        {
            const float frameWidth = std::round((std::min)(width, height * aspect));
            const float frameHeight = std::round((std::min)(height, width / aspect));
            return { std::floor((width - frameWidth) * .5f), std::floor((height - frameHeight) * .5f), frameWidth, frameHeight };
        }
    };
}
