#include "StageProjection.hpp"
#include "StageGeometry.hpp"

namespace ui
{
    namespace
    {
        struct RetailDisplay
        {
            static const blackout::GPointer<blackout::GPointer<const RetailDisplay>> Current;
            blackout::Padding<0x0C> BeforeMode;
            std::uint8_t Widescreen;
            blackout::Padding<0xD428 - 0x0D> BeforeSize;
            std::int32_t Width, Height;
        };

        constexpr blackout::GPointer<blackout::GPointer<const RetailDisplay>> RetailDisplay::Current{ 0x2D67F4 };
        static_assert(offsetof(RetailDisplay, Widescreen) == 0x0C && offsetof(RetailDisplay, Width) == 0xD428);

    }

    bool StageProjection::forPage(const retail::MenuRequest& page, StageProjection& result)
    {
        const auto display = *RetailDisplay::Current;
        if (!display || display->Width <= 0 || display->Height <= 0 || !(page.StageScaleX > 0 && page.StageScaleY > 0))
            return false;
        result = { page.StageScaleX / display->Width, page.StageScaleY / display->Height,
                   display->Widescreen ? StageGeometry::horizontalInset() : 0.f };
        return true;
    }

}
