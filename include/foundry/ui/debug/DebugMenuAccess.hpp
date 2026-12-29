#pragma once

#include <foundry/events/Event.hpp>

namespace foundry::ui::debug
{
    /// A mod may suspend the F7 workspace while it owns the current session.
    ///
    /// @note Published on the title thread only when launched with --cheats.
    /// Any veto applies to open, pinned and hidden tools for the current frame.
    class DebugMenuAccess final : public events::EventOf<DebugMenuAccess>
    {
    public:
        static constexpr std::string_view Name = "foundry.debug-menu.access"; ///< Event bus key.

        /// Close the workspace and block entry until the restriction is lifted.
        void Deny() noexcept
        {
            denied = true;
        }

        /// @return Whether any subscriber denied the workspace this frame.
        bool IsDenied() const noexcept
        {
            return denied;
        }

    private:
        bool denied = false; ///< Later subscribers cannot clear an earlier veto.
    };
}
