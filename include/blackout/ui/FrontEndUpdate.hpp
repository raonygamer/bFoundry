#pragma once

#include <blackout/Export.hpp>

#include <blackout/fixes/FrontEndLayout.hpp>
#include <blackout/hooks/OwnedHookGroup.hpp>

#include <functional>
#include <string_view>
#include <vector>

namespace bjit
{
    class Recompiler;
}

namespace blackout::ui
{
    // The front end's update, each frame the front end runs: right after it has read the
    // frame's press and before it runs the page, where the menus and their input change what
    // the page takes. One hook for all of them, which runs their handlers in the order they
    // were added, on the title's thread.
    class BLACKOUT_API FrontEndUpdate
    {
    public:
        using Handler = std::function<void(fixes::layout::FrontEnd&)>;

        explicit FrontEndUpdate(bjit::Recompiler& recompiler);
        FrontEndUpdate(const FrontEndUpdate&) = delete;
        FrontEndUpdate& operator=(const FrontEndUpdate&) = delete;

        // Runs handler each update, after those added before it; false, and never runs it,
        // where the game's code is not as the hook expects, which needs named. Added before
        // the title runs, and outlived by what it runs.
        bool add(std::string_view needs, Handler handler);

    private:
        std::vector<Handler> m_Handlers;
        bool m_Present = false;
        // Last, so that its hook goes first.
        hooks::OwnedHookGroup m_Hooks;
    };
}
