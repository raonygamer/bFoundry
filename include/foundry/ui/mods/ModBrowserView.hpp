#pragma once

#include <foundry/ui/mods/ModCatalog.hpp>
#include <foundry/ui/screens/MovieStage.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace foundry::ui::mods
{
    /// Active interaction in the full-screen browser.
    enum class BrowserFocus
    {
        Download, ///< Review third-party executable content before fetching it.
        List,     ///< Navigate cards in the current tab.
        Actions,  ///< Scroll the description and operate on the selected entry.
        Files,    ///< Read this profile's published revisions.
        Import,   ///< Review proposed package changes.
        Restart   ///< Confirm a restart.
    };

    /// Pointer targets of the browser, including controls replaced during confirmation.
    enum class BrowserTarget
    {
        Tab,     ///< Direct tab hit with the tab index.
        Section, ///< Overview or Files within an online profile.
        None,    ///< Outside the interactive controls.
        List,    ///< One of the visible packages.
        Details, ///< Description or package review.
        Toggle,  ///< Activation shortcut or focused action.
        Import,  ///< Package picker.
        Restart, ///< Restart prompt.
        Confirm, ///< Activate the focused control.
        Back,    ///< Leave the active pane.
        Cancel,  ///< Reject a confirmation.
        Accept   ///< Accept a confirmation.
    };

    /// A keyboard and controller shortcut shared by the drawing and input paths.
    struct BrowserShortcut
    {
        std::string_view Key; ///< Desktop key name.
        std::int32_t Button;  ///< Controller button in console order.
    };

    /// Package cards, detail view and confirmation pages.
    ///
    /// @note Lives on the title thread. All node handles belong to the containing scene.
    class FOUNDRY_API ModBrowserView
    {
    public:
        static constexpr BrowserShortcut Toggle = { "T", 3 };   ///< Y or Triangle.
        static constexpr BrowserShortcut Import = { "I", 2 };   ///< X or Square.
        static constexpr BrowserShortcut Restart = { "R", 12 }; ///< Start or Options.
        static constexpr BrowserShortcut Previous = { "Q", 5 }; ///< Left bumper.
        static constexpr BrowserShortcut Next = { "E", 4 };     ///< Right bumper.

        static constexpr std::size_t Columns = 2; ///< Number of cards in one row.

        /// Keeps the visible window row-aligned, including incomplete final rows.
        ///
        /// @param first Previous window start.
        /// @param selected Focused card index.
        /// @param count Size of the listing.
        /// @return First card index or zero for an empty page.
        static constexpr std::size_t FirstVisible(std::size_t first, std::size_t selected, std::size_t count) noexcept
        {
            if (!count)
                return 0;
            const auto end = (count - 1) / Columns;
            const auto last = end < Rows ? 0 : end + 1 - Rows;
            const auto row = selected / Columns;
            auto top = first / Columns;
            if (top > row)
                top = row;
            if (top + Rows <= row)
                top = row + 1 - Rows;
            return (top > last ? last : top) * Columns;
        }

        /// Moves to an adjacent card, stopping at page edges.
        ///
        /// @param selected Current index.
        /// @param count Number of visible and offscreen items.
        /// @param vertical Move between rows.
        /// @param forward Move down or right.
        /// @return Destination, preserving focus when movement is impossible.
        static constexpr std::size_t Adjacent(std::size_t selected, std::size_t count, bool vertical, bool forward) noexcept
        {
            if (selected >= count)
                return 0;
            if (!vertical)
            {
                if (forward)
                    return selected + 1 < count && (selected + 1) % Columns ? selected + 1 : selected;
                return selected % Columns ? selected - 1 : selected;
            }
            if (!forward)
                return selected >= Columns ? selected - Columns : selected;
            if (selected + Columns < count)
                return selected + Columns;
            return selected / Columns < (count - 1) / Columns ? count - 1 : selected;
        }

        /// Builds the controls once so that a toggle never replaces the page.
        ///
        /// @param nodes Owning scene's tree.
        explicit ModBrowserView(scene::NodeTree& nodes);
        /// Fills the card grid and selects the corresponding details, preserving scroll on a refresh.
        ///
        /// @param catalog Owned snapshot of the runtime and installed packages.
        /// @param selected Current entry.
        /// @param pending Whether to offer Restart.
        /// @param moved Reset the reading position for a new selection.
        void Show(const ModCatalog& catalog, std::size_t selected, bool pending, bool moved);
        /// Resolves a canvas point against the visible controls.
        ///
        /// @param point Position in the scene.
        /// @param index Receives the catalog index for a list hit.
        /// @return The control under the pointer.
        BrowserTarget TargetAt(scene::Point point, std::size_t& index) const;

        /// Checks for a card that opens a detail view.
        ///
        /// @return True if the selected card can open its detail view.
        bool HasActions() const noexcept;

        /// Moves focus between the list, details and confirmation actions.
        ///
        /// @param next Pane to operate.
        /// @param changes Import preview when opening the review.
        void Focus(BrowserFocus next, std::vector<std::string> changes = {});
        /// Replaces the loading message with the open profile's file history.
        ///
        /// @param history Formatted revision metadata.
        void ShowFiles(std::vector<ModDetail> history);
        /// Changes the focused confirmation action.
        ///
        /// @param accept Whether to highlight the affirmative action.
        void SelectAction(bool accept);
        /// Moves one line in details or one page in the package review.
        ///
        /// @param forward Down or right when true.
        /// @return Whether the reading position changed.
        bool Scroll(bool forward);
        /// Displays the latest package operation's result.
        ///
        /// @param text Message or empty string to clear.
        void SetMessage(std::string text);
        /// Refreshes device legends and reflows content when its measured width changes.
        ///
        /// @param frames Elapsed movie frames, or zero when menu animations are disabled.
        void Update(float frames);

    private:
        static constexpr std::size_t Rows = 2;            ///< Visible rows of cards.
        static constexpr std::size_t Lines = 11;          ///< Maximum visible description lines.
        static constexpr std::size_t Preview = Lines - 3; ///< Review rows below the question, above pagination.

        /// One reusable grid cell.
        struct Card
        {
            scene::NodeID Box;      ///< Entire cell, including its artwork.
            scene::NodeID Byline;   ///< Version and author.
            std::string FullByline; ///< Full metadata for refitting.
            scene::NodeID Name;     ///< Package name.
            std::string FullName;   ///< Original text for refitting on scale and width changes.
            scene::NodeID State;    ///< Enabled state for switchable packages.
        };

        /// Builds the same title, status, credits and icon in the grid and profile header.
        ///
        /// @param card Handles for a cell or the profile identity.
        /// @param parent Slot in which to construct the card.
        void BuildCard(Card& card, scene::NodeID parent);
        /// Fits the title and credits beside the icon.
        ///
        /// @param card Visible card, retaining the full title for wider surfaces.
        void FitName(const Card& card);
        /// Fits any single line without breaking a UTF-8 sequence.
        ///
        /// @param node Text slot.
        /// @param text Unabridged content.
        void Fit(scene::NodeID node, const std::string& text);
        /// Fits a two-line overview in the space below the grid.
        void FitSummary();
        /// Wraps the current paragraphs using their rendered type sizes.
        void Reflow();
        /// Updates only the visible slice of the selected description or preview.
        void ShowLines();
        /// @return Whether package or restart confirmation owns input.
        bool IsDialog() const noexcept;
        /// @return Whether the selected card is open, including locally installed mods.
        bool InDetails() const noexcept;
        /// @return Whether Overview and Files replace the top-level tabs.
        bool InProfile() const noexcept;
        /// Blends the selected card into its profile and reverses the motion on Back.
        void Reveal();
        /// Arranges the visible commands on one footer line.
        void ShowPrompts();

        scene::NodeTree& tree;                         ///< Tree borrowed from the scene.
        std::array<scene::NodeID, 2> sections;         ///< Profile section labels.
        std::array<scene::NodeID, 3> tabs;             ///< Pointer targets and current tab tint.
        std::array<scene::NodeID, 2> bumpers;          ///< Page shortcuts at either end of the tab strip.
        ModTab tab = ModTab::Installed;                ///< Current page.
        bool empty = false;                            ///< Active filter has no selectable rows.
        scene::NodeID pane;                            ///< Detail view used to measure line width.
        scene::NodeID grid;                            ///< Grid of cards, hidden when reading or confirming.
        scene::NodeID summary;                         ///< Context sentence for the focused card.
        scene::NodeID summarySlot;                     ///< Width used for wrapping a two-line summary.
        scene::NodeID blank;                           ///< Empty and offline state.
        std::string blurb;                             ///< Original text before wrapping.
        std::array<Card, Columns * Rows> cards;        ///< Reused cells in the current grid.
        std::array<scene::NodeID, Lines> details;      ///< Reused text lines on the right.
        std::array<screens::GameStringText, 2> labels; ///< Game translations for the footer.
        Card identity;                                 ///< Persistent profile header in Overview and Files.
        scene::NodeID heading;                         ///< Title of a confirmation dialog.
        scene::NodeID page;                            ///< Reading position of a multi-page description.
        scene::NodeID scanning;                        ///< Cell playing its focus flash, if any.
        scene::NodeID position;                        ///< Visible range when the list scrolls.
        scene::NodeID message;                         ///< Result of the last operation.
        scene::NodeID notice;                          ///< Pending restart warning.
        scene::NodeID import;                          ///< Package picker shortcut.
        scene::NodeID restart;                         ///< Restart shortcut.
        scene::NodeID toggle;                          ///< Immediate action shortcut.
        scene::NodeID action;                          ///< Focused action with the confirm glyph.
        scene::NodeID confirm;                         ///< Confirmation prompt.
        scene::NodeID back;                            ///< Return prompt.
        scene::NodeID scroll;                          ///< Directional prompt for reading further.
        scene::NodeID choices;                         ///< Paired buttons shown only during confirmation.
        scene::NodeID cancel;                          ///< Safe initial action in a confirmation.
        scene::NodeID accept;                          ///< Apply or restart action.
        std::vector<ModDetail> files;                  ///< Published revisions for the current selection.
        std::vector<ModDetail> description;            ///< Current listing before wrapping.
        std::vector<std::string> preview;              ///< Pending import changes.
        std::vector<ModDetail> lines;                  ///< Measured lines in the detail view.
        float reveal = 0.f;                            ///< Progress from card grid to profile.
        std::size_t slotIndex = 0;                     ///< Focused cell, for directional opening.
        std::size_t first = 0;                         ///< First installed mod in the viewport.
        std::size_t reviewOffset = 0;                  ///< Reading position to restore on a cancelled download.
        std::size_t offset = 0;                        ///< First visible detail or preview line.
        float width = 0.f;                             ///< Last measured width.
        BrowserFocus focus = BrowserFocus::List;       ///< Active controls.
        bool canToggle = false;                        ///< Selected entry allows changes.
        bool pendingRestart = false;                   ///< Restart prompt is applicable.
    };
}
