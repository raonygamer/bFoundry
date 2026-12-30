#pragma once

#include <foundry/Export.hpp>

namespace black
{
    struct PropAction;
    struct World;
}

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    /// Preserves passages between units that are still in the world.
    class FOUNDRY_API Passages
    {
    public:
        /// Keeps a door open when its encounter fires and both sides can be reached.
        ///
        /// @param hooks Registrations owned for the lifetime of the title.
        static void Install(HookGroup& hooks);

        /// Identifies a command that seals a passage behind the player.
        ///
        /// @param world Mission whose script is firing.
        /// @param action A live prop action with resolved targets.
        /// @return Whether the mission, output, operation and sole placement match a known closure.
        /// @note Call on the title thread. This tests the command alone so co-op can apply
        ///       its own residency policy during replay. It never changes the command or its links.
        static bool Closes(const black::World& world, const black::PropAction& action) noexcept;
    };
}
