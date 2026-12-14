#pragma once

#include <foundry/Export.hpp>

#include <foundry/black/FrontEnd.hpp>
#include <foundry/ui/ClipGeometry.hpp>
#include <foundry/ui/PointerNavigation.hpp>

#include <functional>
#include <utility>

namespace foundry::ui
{
    class FrontEndUpdate;
}

namespace foundry::input
{
    class DesktopWindow;
    class KeyboardPad;

    /// The mouse in the front end's menus: each frame a menu page runs, it sets the window's menu mode, which
    /// shows the pointer while the keyboard and mouse are used; the pointer then works the menu as
    /// PointerNavigation does, and a click starts a page that waits for a press. Films are not menus. Its hook
    /// runs on the title's thread.
    class FOUNDRY_API MenuPointer
    {
    public:
        /// Connects page navigation to desktop state and synthetic confirmation.
        ///
        /// @param desktopWindow Window supplying normalized pointer input.
        /// @param keyboardPad Keyboard pad receiving press-to-start clicks.
        MenuPointer(DesktopWindow& desktopWindow, KeyboardPad& keyboardPad);

        /// Subscribes pointer navigation to front-end updates.
        ///
        /// @param frontEnd Dispatcher retaining this object by reference.
        /// @return False if the page updates cannot be hooked.
        bool Install(ui::FrontEndUpdate& frontEnd);

        /// Installs a navigation guard before the title runs.
        ///
        /// @param shouldSuspend Predicate yielding pointer ownership to a scene while true.
        void SetSuspended(std::function<bool(const black::FrontEnd&)> shouldSuspend)
        {
            suspended = std::move(shouldSuspend);
        }

        /// Accounts for menu clips drawn away from their authored positions.
        ///
        /// @param offset Offset provider registered before title startup.
        void SetDrawnOffset(ui::PointerNavigation::DrawnOffset offset)
        {
            navigation.SetDrawnOffset(std::move(offset));
        }

    private:
        /// Refreshes menu mode and routes pointer actions on the title thread.
        ///
        /// @param frontEnd Active page receiving generated commands.
        void Update(black::FrontEnd& frontEnd);

        DesktopWindow& window;                                 ///< Borrowed source of pointer and wheel input.
        KeyboardPad& pad;                                      ///< Synthesizes confirmation on pages waiting for a press.
        ui::ClipGeometry geometry;                             ///< Resolves the visible bounds of the page's clips.
        ui::PointerNavigation navigation;                      ///< Maintains hover and click state across updates.
        std::function<bool(const black::FrontEnd&)> suspended; ///< Optional guard for native pages and modal scenes.
        bool down = false;                                     ///< Previous primary button state for click detection.
    };
}
