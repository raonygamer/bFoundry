#pragma once

#include <foundry/ui/PageScene.hpp>
#include <foundry/ui/mods/ModBrowserView.hpp>
#include <foundry/ui/options/OptionCatalog.hpp>

namespace foundry::ui::screens
{
    /// Fullscreen mod manager shared by title and pause, with card navigation and a separate detail view.
    class FOUNDRY_API ModsScene final : public PageScene
    {
    public:
        /// Opens the browser with the runtime selected by default.
        ///
        /// @param menu Parent options menu.
        /// @param selection Preferred listing index.
        /// @param message Last package operation's result.
        /// @return Fresh browser in the current movie slot.
        static std::unique_ptr<PageScene> Make(options::OptionMenus menu, std::size_t selection = 0, std::string message = {});

        /// Initializes the fade and ignores shortcuts already held on entry.
        ///
        /// @param frontEnd Front end entering the browser.
        void Prepare(black::FrontEnd& frontEnd) override;
        /// Samples shortcuts, package progress and the current pane's commands.
        ///
        /// @param frontEnd Active title or pause front end.
        void FrontEndUpdate(black::FrontEnd& frontEnd) override;
        /// Fades the entire browser including its backdrop.
        ///
        /// @return Whether the registry must wait for the fade.
        bool Release() override;
        /// Reports completion of the outgoing transition.
        ///
        /// @return True when fully hidden.
        bool IsPlayedOut() const override;

    protected:
        /// Advances the transition and refreshes the native controls.
        ///
        /// @param time Frame duration supplied by the scene stack.
        /// @param input Remaining mouse gestures after overlays.
        void Update(const scene::FrameTime& time, scene::SceneInput& input) override;

    private:
        /// Starts a visit without retaining pointers to live mods.
        ///
        /// @param parent Destination of Back from the mod list.
        /// @param selection Initial position.
        ModsScene(options::OptionMenus parent, std::size_t selection);
        /// Refreshes the snapshot and tracks the selected package by UUID.
        void Refresh();
        /// Samples rising edges of native page shortcuts.
        ///
        /// @return Toggle, Import, Restart, Previous and Next presses in that order.
        std::array<bool, 5> Pressed();
        /// Moves to a different tab with its remembered selection.
        ///
        /// @param index Destination tab index.
        void SwitchTab(std::size_t index);
        /// Opens a profile section without losing the underlying card selection.
        ///
        /// @param files True for revision history, false for the overview.
        void Section(bool files);
        /// Requests an activation change and updates the list in place.
        void Toggle();
        /// Routes hover, list and detail scrolling, and visible shortcut clicks.
        ///
        /// @param gesture Pointer activity on this page.
        /// @param pressed Shortcut edges, including any clicked shortcuts.
        /// @return Command for the active pane or confirmation.
        black::MenuInput PointAt(const Pointer& gesture, std::array<bool, 5>& pressed);
        /// Selects an entry and resets its reading position.
        ///
        /// @param index Valid index of the visible listing.
        void SelectMod(std::size_t index);

        /// Dispatches commands in the browser's two columns.
        ///
        /// @param command Press from the front end.
        void Navigate(black::MenuInput command);
        /// Handles paging, cancellation and acceptance of the current confirmation.
        ///
        /// @param command Press from the front end.
        void Confirm(black::MenuInput command);

        options::OptionMenus menu;                                    ///< Return destination.
        mods::ModBrowserView view;                                    ///< Layout and reading position of the two panes.
        mods::ModTab tab = mods::ModTab::Installed;                   ///< Active tab.
        std::array<std::size_t, 3> positions = {};                    ///< Remembered selection per page.
        bool loadingFiles = false;                                    ///< Waiting for this profile's file list.
        bool requested = false;                                       ///< Whether this visit has requested the public catalogue.
        mods::ModCatalog catalog;                                     ///< Owned data surviving live reloads.
        std::uint64_t revision = 0;                                   ///< Mod manager revision of the snapshot.
        std::uint64_t language = 0;                                   ///< Caption revision of the active view.
        std::size_t selected;                                         ///< Selected index, clamped on refresh.
        mods::BrowserFocus downloadOrigin = mods::BrowserFocus::List; ///< Screen underneath the download prompt.
        mods::BrowserFocus focus = mods::BrowserFocus::List;          ///< Pane receiving input.
        std::array<bool, 5> held = {};                                ///< Previous shortcut states.
        bool accept = false;                                          ///< True when the affirmative action has focus.
        bool pending = false;                                         ///< Manager requests a restart.
        bool leaving = false;                                         ///< Closing while still drawn.
        float opacity = 0.f;                                          ///< Progress of the fade, from hidden to fully open.
    };
}
