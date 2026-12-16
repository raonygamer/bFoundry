#pragma once

#include <foundry/ui/options/OptionNavigator.hpp>
#include <foundry/ui/screens/MenuPageScene.hpp>

namespace foundry::ui::screens
{
    /// A catalog page, including linked pages and rows with their own details.
    class FOUNDRY_API OptionPageScene final : public MenuPageScene
    {
    public:
        /// Opens a root entry using the same navigator as the developer tools.
        ///
        /// @param menu Active front end.
        /// @param id Registered root ID.
        /// @param movie Whether BLACK loaded a dedicated movie for this root.
        /// @return Null if this entry is unavailable.
        static std::unique_ptr<PageScene> Make(options::OptionMenus menu, std::string_view id, bool movie);

        /// Synchronizes action prompts and polling with the beginning of the page.
        ///
        /// @param frontEnd Front end showing the page.
        void Prepare(black::FrontEnd& frontEnd) override;

    protected:
        /// Follows keyboard and pointer selection with the current row's help text.
        ///
        /// @param time Frame timing from the scene stack.
        /// @param input Remaining mouse gestures after overlays.
        void Update(const scene::FrameTime& time, scene::SceneInput& input) override;

        /// Dispatches page input capture, mapped commands and adjustment.
        ///
        /// @param frontEnd Live front end.
        /// @param input Keyboard, pad or pointer command.
        /// @param shortcut Clicked command after the standard prompts.
        /// @return Whether this page consumed the frame's input.
        bool HandleInput(black::FrontEnd& frontEnd, black::MenuInput input, std::optional<std::size_t> shortcut) override;

        /// Selects a link or invokes the row, including a value with separate settings.
        ///
        /// @param frontEnd Owner of the movie.
        /// @param row Display index.
        /// @return Whether the action succeeded.
        bool Confirm(black::FrontEnd& frontEnd, std::size_t row) override;

        /// Returns to the previous page, restoring its selection.
        ///
        /// @param frontEnd Owner of the movie.
        /// @return Whether the transition started.
        bool GoBack(black::FrontEnd& frontEnd) override;

    private:
        /// One visit to a top-level entry. The active scene owns it until the next page takes it.
        struct Visit
        {
            /// Starts an empty path with the selected menu as its return point.
            ///
            /// @param catalog Catalog holding all navigable roots.
            /// @param menu Title or pause menu.
            /// @param id Root page ID.
            /// @param movie True for a separate setup movie.
            Visit(options::OptionCatalog& catalog, options::OptionMenus menu, std::string_view id, bool movie) :
                Navigator(catalog),
                Menu(menu),
                ID(id),
                Movie(movie)
            {
            }

            options::OptionNavigator Navigator; ///< Validates links and owns the open and close lifecycle.
            options::OptionMenus Menu;          ///< Entry point for Back.
            std::string ID;                     ///< Root catalog key.
            bool Movie;                         ///< Whether Back must return through the game's own loader.
            bool PreviewOpen = false;           ///< The world preview has already been opened by this visit.
            bool Details = false;               ///< The current page shares its Apply binding with row settings.
            std::vector<std::size_t> Focus;     ///< Selection in each parent.
        };

        /// Lays out the current page without reopening it.
        ///
        /// @param visit Navigation path.
        /// @param selection Preferred display index.
        /// @return New scene reflecting currently active contributors.
        static std::unique_ptr<PageScene> Build(std::unique_ptr<Visit> visit, std::size_t selection);

        /// Creates a native page for the selected rows.
        ///
        /// @param design Shared menu layout.
        /// @param path Root and previous selections.
        /// @param order Visible catalog indexes.
        OptionPageScene(const MenuPageDesign& design, std::unique_ptr<Visit> path, std::vector<std::size_t> order);

        /// Routes a step or press and transfers navigation to a new page when it opens one.
        ///
        /// @param direction Negative for left, positive for right, zero for Confirm.
        /// @param details Whether the SETTINGS prompt was pressed.
        /// @return Whether the row accepted the command.
        bool Change(int direction, bool details = false);

        /// Refreshes dynamic readouts and action availability.
        ///
        /// @param definition Validated current page.
        void Refresh(const options::OptionPage& definition);

        bool warning = false;             ///< Only Back and explicit acknowledgement are active during a notice.
        bool toggling = false;            ///< The confirm prompt currently advertises the focused switch.
        std::unique_ptr<Visit> visit;     ///< Null during the outgoing transition to the next scene.
        std::vector<std::size_t> indices; ///< Displayed rows mapped to the catalog.
        scene::NodeID help = {};          ///< Fixed caption above the prompts on pages with help.
        std::size_t described = SIZE_MAX; ///< Display index last shown in the caption.
        std::uint64_t language = 0;       ///< Catalog revision of the visible caption.
        std::array<bool, 2> held = {};    ///< Previous command levels for edge-triggered actions.
    };
}
