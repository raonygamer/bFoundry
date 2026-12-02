#pragma once
#include "ui/menu/MoviePageState.hpp"
#include "ui/menu/PointerNavigation.hpp"
#include <blackout/ModAPI.hpp>
#include <blackout/SceneSnapshot.hpp>
#include <blackout/WindowPointer.hpp>

namespace input
{
    class MenuPointer
    {
    public:
        static bool start(const blackout::ModAPI& api);
        static void stop();

    private:
        static MenuPointer s_Instance;
        const blackout::WindowPointer* m_Window{};
        const blackout::SceneSnapshot* m_Snapshot{};
        ui::PointerNavigation m_Navigation;
        ui::MoviePageState m_Page;
        bool m_Down{};
        void update(const blackout::MovieInputFrame& frame);
    };
}
