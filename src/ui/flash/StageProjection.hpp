#pragma once
#include <blackout/RetailMenuRequest.hpp>

namespace ui
{
    struct StageProjection
    {
        float ScaleX, ScaleY, Inset;
        static bool forPage(const retail::MenuRequest& page, StageProjection& result);
    };

}
