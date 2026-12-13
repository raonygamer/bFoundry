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

namespace foundry::ui
{
    /// The front end's update, each frame the front end runs.
    ///
    /// It comes right after the front end has read the frame's press and before it runs the
    /// page, where the menus and their input change what the page takes. One hook for all of
    /// them, which runs their handlers in the order they were added.
    ///
    /// @note Handlers run on the title's thread.
    class FOUNDRY_API FrontEndUpdate
    {
    public:
        /// What runs each update, given the front end.
        using Handler = std::function<void(black::FrontEnd&)>;

        /// Hooks the front end's update, where the game's code is as the hook expects.
        ///
        /// @param machine The guest machine whose code is hooked; outlives this.
        explicit FrontEndUpdate(bjit::guest::Machine& machine);
        /// Keeps the update hook bound to its original dispatcher.
        FrontEndUpdate(const FrontEndUpdate&) = delete;
        /// Prevents replacing a dispatcher while its hook is installed.
        FrontEndUpdate& operator=(const FrontEndUpdate&) = delete;

        /// Runs a handler each update, after those added before it.
        ///
        /// @param needs What needs the hook, named in the warning logged where it is missing.
        /// @param handler What runs.
        /// @return False, and @p handler never runs, where the game's code is not as the hook
        ///     expects.
        /// @note Added before the title runs, and outlived by what it runs.
        bool Add(std::string_view needs, Handler handler);

    private:
        std::vector<Handler> handlers; ///< The handlers, in the order added.
        bool present = false;          ///< Whether the game's code was as the hook expects.
        /// The front end's update hook.
        ///
        /// @note Last, so that its hook goes first.
        hooks::OwnedHookGroup hooks;
    };
}
