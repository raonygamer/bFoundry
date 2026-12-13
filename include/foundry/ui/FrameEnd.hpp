#pragma once

#include <foundry/Export.hpp>

#include <foundry/hooks/OwnedHookGroup.hpp>

#include <cstdint>
#include <functional>
#include <string_view>
#include <vector>

namespace bjit::guest
{
    class Machine;
}

namespace foundry::ui
{
    /// The end of the game's frame, each frame it draws, in the front end and in play alike.
    ///
    /// It comes once the world, the HUD and the menus' movies are drawn, and before the
    /// display. One hook for all that draw over the frame, which runs their handlers by layer,
    /// then in the order they were added.
    ///
    /// @note Handlers run on the title's thread.
    class FOUNDRY_API FrameEnd
    {
    public:
        /// What runs at the frame's end.
        using Handler = std::function<void()>;

        /// Where a handler runs among the others.
        enum class Layer : std::uint8_t
        {
            Frame,  ///< What draws over the frame, as the scenes.
            Overlay ///< What draws over everything, after Frame, as the frame counter.
        };

        /// Hooks the frame's end, where the game's code is as the hook expects.
        ///
        /// @param machine The guest machine whose code is hooked; outlives this.
        explicit FrameEnd(bjit::guest::Machine& machine);
        /// Keeps each hook bound to its original list of handlers.
        FrameEnd(const FrameEnd&) = delete;
        /// Prevents replacing handlers underneath the installed hook.
        FrameEnd& operator=(const FrameEnd&) = delete;

        /// Runs a handler each frame, after those of lower layers and those of its own layer
        /// added before it.
        ///
        /// @param needs What needs the hook, named in the warning logged where it is missing.
        /// @param handler What runs.
        /// @param layer Where it runs among the others.
        /// @return False, and @p handler never runs, where the game's code is not as the hook
        ///     expects.
        /// @note Added before the title runs, and outlived by what it runs.
        bool Add(std::string_view needs, Handler handler, Layer layer = Layer::Frame);

    private:
        /// A handler and its layer.
        struct Entry
        {
            Layer On;    ///< The layer it runs in.
            Handler Run; ///< What runs.
        };

        std::vector<Entry> handlers; ///< The handlers, sorted by layer, then in the order added.
        bool present = false;        ///< Whether the game's code was as the hook expects.
        /// The frame's end hook.
        ///
        /// @note Last, so that its hook goes first.
        hooks::OwnedHookGroup hooks;
    };
}
