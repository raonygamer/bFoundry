#pragma once
#include <blackout/GPointer.hpp>
#include <blackout/Padding.hpp>

namespace display
{
    // US display state shared by the world camera and the native 2D stage.
    struct RetailDisplay
    {
        static const blackout::GPointer<blackout::GPointer<RetailDisplay>> Current;
        std::uint32_t ViewportWidth;
        blackout::Padding<8> BeforeWide;
        std::uint8_t Wide;
        blackout::Padding<0xD428 - 0x0D> BeforeWidth;
        std::int32_t StageWidth;
        blackout::Padding<0xD4C0 - 0xD42C> BeforeView;
        float ViewWidth, Aspect;
        blackout::Padding<0xD5B4 - 0xD4C8> BeforeBrightness;
        // the picture setup's brightness, from 0 to 1, which the gamma ramp is built from
        float Brightness;

        static float aspect()
        {
            const auto display = *Current;
            return display && display->Aspect > 0 ? display->Aspect : 4.f / 3.f;
        }
    };

    inline constexpr blackout::GPointer<blackout::GPointer<RetailDisplay>> RetailDisplay::Current{ 0x2D67F4 };
    static_assert(offsetof(RetailDisplay, Wide) == 0xC && offsetof(RetailDisplay, StageWidth) == 0xD428 && offsetof(RetailDisplay, ViewWidth) == 0xD4C0 && offsetof(RetailDisplay, Aspect) == 0xD4C4 && offsetof(RetailDisplay, Brightness) == 0xD5B4);
}
