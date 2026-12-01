#pragma once
#include <blackout/MenuControls.hpp>

namespace presentation
{
    class TitleMenu
    {
    public:
        static bool publish(const blackout::ModAPI& api);
        static void release();

    private:
        struct Buttons
        {
            const char *Page, *LastClip, *SourcePath, *First, *Last;
        };
        static bool update(const blackout::MenuScript& script, const Buttons& buttons);
        static bool confirm(const blackout::MenuScript& script);
        static std::uint32_t sound(std::uint32_t id);
        static const blackout::ModAPI* s_API;
        static blackout::ServiceLease s_Controls;
        static const Buttons* s_Return;
        static bool s_Confirmed;
    };
}
