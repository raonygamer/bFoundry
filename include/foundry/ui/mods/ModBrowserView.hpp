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
    /// Focus within the fullscreen browser. Confirmations replace only the details pane.
    enum class BrowserFocus
    {
        List,    ///< Navigate installed mods.
        Actions, ///< Scroll the description and operate on the selected entry.
        Import,  ///< Review proposed package changes.
        Restart  ///< Confirm a restart.
    };

    /// Pointer targets of the browser, including controls replaced during confirmation.
    enum class BrowserTarget
    {
        None,    ///< Outside the interactive controls.
        List,    ///< One of the visible packages.
        Details, ///< Description or package review.
        Toggle,  ///< Activation shortcut or focused action.
        Import,  ///< Package picker.
        Restart, ///< Restart prompt.
        Select,  ///< Advance through the list or description.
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

    /// The browser's two columns, their fixed row slots, prompts and review pages.
    ///
    /// @note Lives on the title thread. All node handles belong to the containing scene.
    class FOUNDRY_API ModBrowserView
    {
    public:
        static constexpr BrowserShortcut Toggle = { "T", 3 };  ///< Y or Triangle.
        static constexpr BrowserShortcut Import = { "I", 2 };  ///< X or Square.
        static constexpr BrowserShortcut Restart = { "R", 4 }; ///< Black or right bumper.

        /// Builds the controls once so that a toggle never replaces the page.
        ///
        /// @param nodes Owning scene's tree.
        explicit ModBrowserView(scene::NodeTree& nodes);
        /// Fills the list and selects the corresponding details, preserving scroll on a refresh.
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

        /// Tests whether the selected mod has an action or further lines to read.
        ///
        /// @return True if moving focus to the right would offer another control.
        bool HasActions() const noexcept;

        /// Moves focus between the list, details and confirmation actions.
        ///
        /// @param next Pane to operate.
        /// @param changes Import preview when opening the review.
        void Focus(BrowserFocus next, std::vector<std::string> changes = {});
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
        /// @param frames Elapsed movie frames, or zero when menu animations are disabled.
        void Update(float frames);

    private:
        static constexpr std::size_t Rows = 8;            ///< Installed packages visible at once.
        static constexpr std::size_t Lines = 11;          ///< Maximum visible description lines.
        static constexpr std::size_t Preview = Lines - 3; ///< Review rows below the question, above pagination.

        /// Fixed width list row with a trailing optional state.
        struct Row
        {
            scene::NodeID Box;    ///< Selection fill independent of text width.
            scene::NodeID Name;   ///< Package name.
            std::string FullName; ///< Original text for refitting on scale and width changes.
            scene::NodeID State;  ///< Enabled state for switchable packages.
        };

        /// Fits a mod name within the space left by its state label.
        ///
        /// @param row Visible row, retaining the full title for wider surfaces.
        void FitName(const Row& row);
        /// Fits any single line without breaking a UTF-8 sequence.
        ///
        /// @param node Text slot.
        /// @param text Unabridged content.
        void Fit(scene::NodeID node, const std::string& text);
        /// Wraps the current paragraphs using their rendered type sizes.
        void Reflow();
        /// Updates only the visible slice of the selected description or preview.
        void ShowLines();
        /// Switches between quick toggle, action and locked state.
        void ShowPrompts();

        scene::NodeTree& tree;                         ///< Tree borrowed from the scene.
        scene::NodeID pane;                            ///< Details column for measuring line width.
        std::array<Row, Rows> rows;                    ///< Reused slots in the left column.
        std::array<scene::NodeID, Lines> details;      ///< Reused text lines on the right.
        std::array<screens::GameStringText, 3> labels; ///< Game translations for the footer.
        scene::NodeID heading;                         ///< Selected package or review title.
        scene::NodeID version;                         ///< Version opposite the package name.
        scene::NodeID page;                            ///< Reading position of a multi-page description.
        scene::NodeID scanning;                        ///< Selector playing the menu scan, if any.
        std::string fullHeading;                       ///< Unabridged package name when reflowing.
        std::size_t highlighted = 0;                   ///< Visible slot holding the selection.
        scene::NodeID position;                        ///< Visible range when the list scrolls.
        scene::NodeID message;                         ///< Result of the last operation.
        scene::NodeID notice;                          ///< Pending restart warning.
        scene::NodeID import;                          ///< Package picker shortcut.
        scene::NodeID restart;                         ///< Restart shortcut.
        scene::NodeID toggle;                          ///< Immediate action shortcut.
        scene::NodeID action;                          ///< Focused action with the confirm glyph.
        scene::NodeID locked;                          ///< Reason no action is offered.
        scene::NodeID confirm;                         ///< Confirmation prompt.
        scene::NodeID back;                            ///< Return prompt.
        scene::NodeID select;                          ///< Directional prompt for changing the selection.
        scene::NodeID scroll;                          ///< Directional prompt for reading further.
        scene::NodeID cancel;                          ///< Safe initial action in a confirmation.
        scene::NodeID accept;                          ///< Apply or restart action.
        std::vector<ModDetail> description;            ///< Current listing before wrapping.
        std::vector<std::string> preview;              ///< Pending import changes.
        std::vector<ModDetail> lines;                  ///< Measured lines of the current right pane.
        std::size_t first = 0;                         ///< First installed mod in the viewport.
        std::size_t offset = 0;                        ///< First visible detail or preview line.
        float width = 0.f;                             ///< Last measured width.
        BrowserFocus focus = BrowserFocus::List;       ///< Active controls.
        bool canToggle = false;                        ///< Selected entry allows changes.
        bool pendingRestart = false;                   ///< Restart prompt is applicable.
    };
}
