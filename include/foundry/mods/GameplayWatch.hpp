#pragma once

#include <foundry/Export.hpp>

#include <foundry/hooks/OwnedHookGroup.hpp>

namespace bjit::guest
{
    class Machine;
}

namespace foundry::mods
{
    class ModManager;

    // Tells the mod manager, each frame, whether the game is in a level's gameplay: a game
    // and a world, and a state other than the front end's. From the front end's update
    // (0x124330), which the game's loop runs each frame, on the title's thread.
    class FOUNDRY_API GameplayWatch
    {
    public:
        // manager outlives the watch.
        GameplayWatch(bjit::guest::Machine& recompiler, ModManager& manager);
        GameplayWatch(const GameplayWatch&) = delete;
        GameplayWatch& operator=(const GameplayWatch&) = delete;

        // Whether the game is in a level's gameplay now.
        static bool gameplay() noexcept;

    private:
        ModManager& m_Manager;
        // Last, so that its hook goes first.
        hooks::OwnedHookGroup m_Hooks;
    };
}
