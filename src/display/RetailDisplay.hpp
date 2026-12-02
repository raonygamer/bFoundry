#pragma once
#include <blackout/GPointer.hpp>
#include <blackout/Padding.hpp>

namespace display
{
    // US display state shared by the world camera and the native 2D stage.
    struct RetailDisplay
    {
        static const blackout::GPointer<blackout::GPointer<const RetailDisplay>> Current;
        blackout::Padding<0xD4C4> BeforeAspect;
        float Aspect;

        static float aspect()
        {
            const auto display = *Current;
            return display && display->Aspect > 0 ? display->Aspect : 4.f / 3.f;
        }
    };

    inline constexpr blackout::GPointer<blackout::GPointer<const RetailDisplay>> RetailDisplay::Current{ 0x2D67F4 };
    static_assert(offsetof(RetailDisplay, Aspect) == 0xD4C4);
}
