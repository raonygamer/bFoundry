#pragma once

#include <foundry/Export.hpp>

#include <foundry/hooks/OwnedHookGroup.hpp>

namespace bjit::guest
{
    class Machine;
}

/// Package discovery, dependency resolution and mod lifetimes.
namespace foundry::mods
{
    class ModManager;

    /// Tells the mod manager, each frame, whether the game is in a level's gameplay: a game
    /// and a world, and a state other than the front end's.
    ///
    /// @note Runs from the front end's update, on the title's thread.
    /// @note Assumes the game's loop runs the front end's update (0x124330) each frame; where
    ///       its code is not as expected, the watch warns and the mods' activation is left
    ///       off.
    /// @see ModManager::Update
    class FOUNDRY_API GameplayWatch
    {
    public:
        /// Hooks the front end's update to report to @p modManager.
        ///
        /// @param machine The guest machine whose code is hooked.
        /// @param modManager The manager told each frame; it outlives the watch.
        GameplayWatch(bjit::guest::Machine& machine, ModManager& modManager);
        /// Keeps one frame observer per registration.
        GameplayWatch(const GameplayWatch&) = delete;
        /// Keeps one frame observer per registration.
        GameplayWatch& operator=(const GameplayWatch&) = delete;

        /// Whether the game is in a level's gameplay now.
        ///
        /// @return True where the game has a game and a world and is not in the front end.
        static bool IsGameplay() noexcept;

    private:
        ModManager& manager; ///< The manager told each frame.
        /// The hook on the front end's update; last, so that it is destroyed, and its hook
        /// removed, first.
        hooks::OwnedHookGroup hooks;
    };
}
