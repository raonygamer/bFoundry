#pragma once
#include <blackout/ModAPI.hpp>
#include <blackout/PointerInput.hpp>
#include <blackout/RelativePointer.hpp>

namespace input
{
    class CameraInput
    {
    public:
        static bool start(const blackout::ModAPI& api);

    private:
        static const blackout::PointerInput* s_Pointer;
        static const blackout::RelativePointer* s_Relative;
        static bool mouseLook(X86Context& cpu);
        static bool stickLook(X86Context& cpu);
        static bool holdAim(X86Context& cpu);
        static bool aimAssist(X86Context&);
    };
}
