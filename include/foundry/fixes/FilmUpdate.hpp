#pragma once

#include <foundry/Export.hpp>

#include <foundry/black/FrontEnd.hpp>
#include <foundry/hooks/OwnedHookGroup.hpp>

#include <functional>
#include <string_view>
#include <vector>

namespace bjit::guest
{
    class Machine;
}

namespace foundry::fixes
{
    // The front end state's update of its film player (0x20F0DE), each frame the front end runs,
    // before the player steps its film. One hook for all who change the film there, placed
    // as the first is added, which runs their handlers in the order they were added, on the
    // title's thread.
    class FOUNDRY_API FilmUpdate
    {
    public:
        using Handler = std::function<void(black::FrontEndState&)>;

        explicit FilmUpdate(bjit::guest::Machine& recompiler);
        FilmUpdate(const FilmUpdate&) = delete;
        FilmUpdate& operator=(const FilmUpdate&) = delete;

        // Runs handler each update, after those added before it; false, and never runs it,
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
