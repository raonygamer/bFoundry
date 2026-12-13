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
    /// Shares a single instruction hook among features that adjust front-end films.
    ///
    /// @note The front end enters the player update at 0x20F0DE. Handlers run in registration order on the title
    ///       thread before the player steps the film.
    class FOUNDRY_API FilmUpdate
    {
    public:
        /// Receives the live front-end state for this update only.
        using Handler = std::function<void(black::FrontEndState&)>;

        /// Verifies the update site and defers hooking until the first registration.
        ///
        /// @param machine Machine running the title, borrowed for the hook's lifetime.
        explicit FilmUpdate(bjit::guest::Machine& machine);
        /// Keeps the captured dispatcher and its hook at one address.
        FilmUpdate(const FilmUpdate&) = delete;
        /// Keeps the captured dispatcher and its hook at one address.
        FilmUpdate& operator=(const FilmUpdate&) = delete;

        /// Appends a callback, installing the shared hook for the first one.
        ///
        /// @note Register before the title starts and keep any borrowed callback state alive until it stops.
        /// @param needs Name of the dependent feature for diagnostics.
        /// @param handler Callback to retain for every update.
        /// @return False if the instruction check failed, in which case the handler is discarded.
        bool Add(std::string_view needs, Handler handler);

    private:
        std::vector<Handler> handlers; ///< Owned callbacks in dispatch order.
        bool present = false;          ///< Whether the running executable matched the required site.
        /// Last, so that its hook goes first.
        hooks::OwnedHookGroup hooks;
    };
}
