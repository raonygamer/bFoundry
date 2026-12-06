#pragma once

#include <foundry/Export.hpp>

#include <foundry/hooks/OwnedHookGroup.hpp>

#include <functional>
#include <string_view>
#include <vector>

namespace bjit
{
    class Recompiler;
}

namespace foundry::ui
{
    // The end of the game's frame, each frame it draws, in the front end and in play alike:
    // once the world, the HUD and the menus' movies are drawn, and before the display. One
    // hook for all that draw over the frame, which runs their handlers in the order they
    // were added, on the title's thread.
    class FOUNDRY_API FrameEnd
    {
    public:
        using Handler = std::function<void()>;

        explicit FrameEnd(bjit::Recompiler& recompiler);
        FrameEnd(const FrameEnd&) = delete;
        FrameEnd& operator=(const FrameEnd&) = delete;

        // Runs handler each frame, after those added before it; false, and never runs it,
        // where the game's code is not as the hook expects, which needs names. Added before
        // the title runs, and outlived by what it runs.
        bool add(std::string_view needs, Handler handler);

    private:
        std::vector<Handler> m_Handlers;
        bool m_Present = false;
        // Last, so that its hook goes first.
        hooks::OwnedHookGroup m_Hooks;
    };
}
