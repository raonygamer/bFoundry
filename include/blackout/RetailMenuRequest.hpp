#pragma once
#include <algorithm>
#include <blackout/GPointer.hpp>
#include <blackout/Padding.hpp>
#include <string_view>

namespace retail
{
    // The US executable stages a page name here before its Flash player transitions.
    struct MenuRequest
    {
        static const blackout::GPointer<blackout::GPointer<MenuRequest>> Current;
        blackout::Padding<0x374> BeforeCall;
        std::uint32_t CallPending;
        blackout::Padding<0x44C - 0x378> BeforeInput;
        std::uint32_t Input, WaitingForStart;
        std::uint8_t InputEnabled, InputHeldOff;
        blackout::Padding<0x3710 - 0x456> BeforeScale;
        float StageScaleX, StageScaleY;
        blackout::Padding<0x381C - 0x3718> BeforePageState;
        std::uint32_t PageState;
        char TargetPage[32];
        char Page[32];
        blackout::Padding<0x3884 - 0x3860> BeforeRequest;
        std::uint32_t Requested;
        blackout::Padding<4> BeforeLeaving;
        std::uint32_t Leaving;

        bool running(std::string_view name) const
        {
            return PageState == 2 && !Leaving && name.size() < sizeof(Page) &&
                   Page[name.size()] == 0 && std::string_view(Page, name.size()) == name;
        }

        bool open(std::string_view page)
        {
            if (page.empty() || page.size() >= sizeof(TargetPage))
                return false;
            std::ranges::copy(page, TargetPage);
            TargetPage[page.size()] = '\0';
            Requested = 1;
            return true;
        }
    };

    inline constexpr blackout::GPointer<blackout::GPointer<MenuRequest>> MenuRequest::Current{ 0x2D199C };
    static_assert(offsetof(MenuRequest, Input) == 0x44C && offsetof(MenuRequest, InputHeldOff) == 0x455);
    static_assert(offsetof(MenuRequest, StageScaleX) == 0x3710 && sizeof(MenuRequest) == 0x3890);
    static_assert(offsetof(MenuRequest, CallPending) == 0x374 && offsetof(MenuRequest, PageState) == 0x381C);
    static_assert(offsetof(MenuRequest, Page) == 0x3840 && offsetof(MenuRequest, Leaving) == 0x388C);
    static_assert(offsetof(MenuRequest, TargetPage) == 0x3820 && offsetof(MenuRequest, Requested) == 0x3884);
}
