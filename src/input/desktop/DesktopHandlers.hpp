#pragma once
#include <blackout/ModAPI.hpp>
#include <blackout/ServiceDirectory.hpp>

namespace input
{
    class DesktopHandlers
    {
    public:
        static bool start(const blackout::ModAPI& api);
        static bool key(int vk, bool repeat);
        static bool shortcut(int vk);
        static bool motion(int x, int y);
        static bool blocksGame();
        static bool showsCursor();
        static bool applyCursor(unsigned height);

    private:
        static const blackout::ServiceDirectory* s_Directory;
        static const blackout::ModAPI* s_API;
        template <class T, class F>
        static bool visit(F&& callback);
    };
}
