#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/screens/MovieStage.hpp>

#include <foundry/ui/PageScene.hpp>
#include <foundry/ui/animation/MenuSweepAxis.hpp>
#include <foundry/ui/scene/blueprints/ButtonPromptBlueprint.hpp>
#include <foundry/ui/scene/blueprints/RulerBlueprint.hpp>
#include <foundry/ui/screens/TitleMenu.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace foundry::ui::screens
{
    /// A footer prompt pairing an action caption with artwork for the active device.
    struct FOUNDRY_API MenuPrompt
    {
        scene::ButtonPromptBlueprint Button; ///< Device-dependent glyph and footer layout.
        MenuLabel Label;                     ///< Caption resolved from the page's current language.
    };

    /// Main timeline controlling the rulers' opening and closing.
    enum class MenuRulers
    {
        /// FEMain title menu motion.
        FrontEnd,
        /// InGameOn motion, entering less far and resting further right.
        InGame,
        Options,          ///< FEMain optionsmenuxbox motion, close to InGameOn.
        Difficulty,       ///< Narrow window and wide list on the campaign difficulty page.
        Mission,          ///< Map window between the two rails.
        Failure,          ///< Mission Failed brings the opposite rail from the left.
        Keyboard,         ///< VirtualKeyboard opens the full centre window.
        ProfileSlots,     ///< Storage slot list with a wider gap between rulers.
        StorageMessage,   ///< Message box and save progress notices.
        Rewards,          ///< Post-mission unlocks.
        Results,          ///< Score report and mission information.
        ChangeDifficulty, ///< Two-way difficulty selector.
    };

    /// Sequence used to reveal the title, rows and corner markers.
    enum class MenuTextAnim
    {
        /// Display all text immediately.
        None,
        /// Stagger the rows and trace their flashes.
        TitleMenu,
        Options,    ///< Flash the heading before the rows and trace both together.
        Statistics, ///< Reveal the operator heading, then its statistics.
        Difficulty, ///< Reveal the four difficulty rows and finally the description.
        Report,     ///< Scene supplies per-line timings on the menu clock.
    };

    /// Specifies the page column to the right of the ruler, from logo and text to selectable rows and footer
    /// prompts, together with the opening choreography.
    struct FOUNDRY_API MenuPageDesign
    {
        /// The logo, 192 by 24 (common's at 0.75, Core's at 1.5).
        bool Logo = true;
        /// Optional white heading in the game's first font, ITC Machine Std, aligned with the logo lettering.
        std::optional<MenuLabel> Title;
        /// Title field with the movie's width and height extending to the next field, avoiding the movie's
        /// overlap. Defaults to confirmwarning's dimensions.
        scene::Point TitleField = { 238.f, 60.6f };
        /// Optional white message in the menu font. Rows start below its field regardless of the number of
        /// wrapped lines.
        std::optional<MenuLabel> Body;
        std::vector<MenuLabel> Rows; ///< Selectable captions from top to bottom.
        std::size_t Focus = 0;       ///< Preferred zero-based selection, clamped to the last row.
        /// 23 by default, a little closer than the movies' 25 (30 on the confirmation's).
        float RowPitch = 23.f;
        MenuTextAnim TextAnim = MenuTextAnim::TitleMenu; ///< Source of the title and row reveal timing.
        /// Include the title with the rows in the marker sweep as on the options page. By default only the rows
        /// are traced.
        bool MarkersTraceTitle = false;
        scene::RulerType LeftRuler = scene::RulerType::RollingBar; ///< Artwork on the opposite side from ruler_ line 2.
        MenuRulers Rulers = MenuRulers::FrontEnd;                  ///< Movement applied to the two rails and the page.
        bool Values = false;                                       ///< Reserve a wider selector with independently aligned values.
        std::uint8_t ShortcutRow = 0;                              ///< First secondary prompt beside Confirm (1) or Back (2). Zero for a single column.
        std::vector<MenuPrompt> Prompts;                           ///< Footer entries in display order.
    };

    /// Runs the layout, animation and input shared by the title, pause, options and confirmation pages.
    ///
    /// The heading and scrolling rows grow down from the logo. Prompts grow up from the foot. The selector glides
    /// between rows, wrapping on Up and Down, and each page decides how to handle Confirm and Back. See
    /// docs/front-end-pages.md.
    ///
    /// @note BLACK's Main timeline moves the page with ruler_ line 2 as the rulers part and close. TextAnim
    ///       reveals the title and rows under their flashes and traces their bounds with markers.
    class FOUNDRY_API MenuPageScene : public PageScene
    {
    public:
        /// Starts the opening clocks and skips to the open pose with sound when animations are disabled.
        ///
        /// @param frontEnd Front end that loaded this page.
        void Prepare(black::FrontEnd& frontEnd) override;
        /// Handles directions and delegates Confirm and Back, playing the sound for each outcome.
        ///
        /// @note The movies' Update accepts input from the first frame until release or a page request.
        /// @param frontEnd Live state containing the press and any pending destination.
        void FrontEndUpdate(black::FrontEnd& frontEnd) override;
        /// Begins closing if Main reached its open pose.
        ///
        /// @return False for immediate removal before the opening completes.
        bool Release() override;
        /// Checks whether the closing has finished.
        ///
        /// @return True once released and the closing clock reaches its end.
        bool IsPlayedOut() const override;

    protected:
        static constexpr float HeadingPitch = 44.f;                           ///< Minimum space for a heading above a group of controls.
        static constexpr float SectionGap = 8.f;                              ///< Separation between adjacent groups of text.
        static constexpr scene::Colour RowTint = ShadedFromARGB(0xFF6F917C);  ///< Normal menu ink before the display ramp.
        static constexpr float ValueBoxWidth = 372.f;                         ///< Selector span for two-column rows.
        static constexpr float ValueInset = 10.f;                             ///< Clear space at each end of a two-column selector.
        static constexpr float ValueWidth = ValueBoxWidth - 2.f * ValueInset; ///< Usable width for labels and values.

        /// Position of a non-scrolling block beside the list in the menu's vertical stack.
        enum class Section
        {
            AboveRows,    ///< Between the heading and the first visible row.
            BelowRows,    ///< Immediately after the last visible row.
            Heading,      ///< Secondary heading aligned with the title, before other sections.
            AbovePrompts, ///< After the scrolling viewport, anchored above the bindings.
        };

        /// Places content behind both rulers in the aperture between the rails.
        ///
        /// @return Slot covering the open window. A click in this slot confirms the page.
        scene::NodeID AddWindowContent();

        /// Clips window artwork to the current opening as the rails separate and close.
        ///
        /// @param content Slot supplied by AddWindowContent.
        void ClipWindowContent(scene::NodeID content);

        /// Inserts a fitted stack aligned with the row labels.
        ///
        /// @param location Place before or after the scrolling viewport.
        /// @return Section receiving content in display order.
        scene::NodeID AddSection(Section location);

        /// Installs a caption and tracks the source needed for later refreshes.
        ///
        /// @param node Live text node.
        /// @param label Literal, translated or game string descriptor.
        /// @param big Use the game's first font for a large heading.
        void AddLabel(scene::NodeID node, const MenuLabel& label, bool big = false);

        /// Adds menu text to a fitted field, tracking font and language changes.
        ///
        /// @param parent Container in the page.
        /// @param label Source of the caption.
        /// @param tint Text colour before the game's display ramp.
        /// @param wrapWidth Positive wrapping width, or zero for one line.
        /// @return Text node whose literal value the page may update.
        scene::NodeID AddCaption(scene::NodeID parent, const MenuLabel& label, scene::Colour tint = Shaded, float wrapWidth = 0.f);

        /// Adds a caption using the title face for small headings or the menu face for prose.
        ///
        /// @param parent Section or field receiving the text.
        /// @param label Text source.
        /// @param tint Colour before the display ramp.
        /// @param wrapWidth Maximum line width, or zero for one line.
        /// @param big Select the title face.
        /// @return Text node whose literal value the page may update.
        scene::NodeID AddCaption(scene::NodeID parent, const MenuLabel& label, scene::Colour tint, float wrapWidth, bool big);

        /// Title-face text and the flash which crosses its field.
        struct Heading
        {
            scene::NodeID Text;                   ///< Caption beneath the flash.
            scene::NodeID Flash;                  ///< Field-width overlay.
            scene::NodeID Box;                    ///< Pulsing white rectangle.
            std::array<scene::NodeID, 5> Squares; ///< Staggered moving strokes.
        };

        /// Builds a field-width flash above a heading.
        ///
        /// @param parent Field holding the text.
        /// @param text Heading caption.
        /// @return Nodes used by ShowHeading.
        Heading MakeHeading(scene::NodeID parent, scene::NodeID text);

        /// Samples the blink used when a row appears.
        /// @param since Fractional frames from the start of the blink.
        /// @return White overlay opacity, zero outside the blink.
        static float RowFlashOpacity(float since);

        /// Plays the shared five-stroke flash independently of the caption's reveal.
        /// @param heading Field with its flash nodes.
        /// @param since Fractional frames relative to the first stroke.
        void ShowFlash(const Heading& heading, float since);

        /// Adds a line in the movie's title face.
        ///
        /// @param parent Container positioned by the page.
        /// @param label Localized heading or game-supplied text.
        /// @return Heading handles for the page's own reveal timing.
        Heading AddHeading(scene::NodeID parent, const MenuLabel& label);

        /// Shows a heading on TextAnim's clock, with its moving square flash.
        ///
        /// @param heading Live heading belonging to this page.
        /// @param at Frame at which the caption first appears.
        /// @param lead Frames by which the flash precedes the text.
        void ShowHeading(const Heading& heading, float at, float lead = 0.f);

        /// Elapsed fractional frames shared by the rails and this page's own effects.
        /// @return Step for the current update after menu speed, zero with animations disabled.
        float GetFrameStep() const noexcept
        {
            return frameStep;
        }

        /// Current fractional frame of the page's text animation.
        ///
        /// @return Final frame when animations have been skipped.
        float GetTextFrame() const noexcept
        {
            return textFrame;
        }

        /// Appends a read-only pair to a page built without buttons.
        ///
        /// @param label Localized name.
        /// @param value Formatted result.
        /// @param emphasized Use white on both sides of the line.
        void AddStatistic(const MenuLabel& label, const MenuLabel& value, bool emphasized = false);

        /// Reserves room beside a row caption for a symbol that shares its highlight and reveal.
        ///
        /// @param index Row in display order.
        /// @param width Advance before the caption, including the gap.
        /// @return Leading slot or an empty handle for an invalid row or width.
        scene::NodeID AddRowPrefix(std::size_t index, float width);

        /// Reserves room after a row's value for a symbol that shares its highlight, reveal and clip.
        ///
        /// @param index Row in display order.
        /// @param width Advance after the value, including the gap.
        /// @return Trailing slot, or an empty handle for a row without a value, a meter row or an invalid width.
        scene::NodeID AddRowSuffix(std::size_t index, float width);

        /// Shows or hides the selector and button prompts together while a page is busy.
        ///
        /// @param visible Whether to draw the controls.
        void ShowControls(bool visible);

        /// Shows or hides both rails and all content carried by them during a page introduction.
        ///
        /// @param visible Whether the page should appear yet.
        void ShowMenu(bool visible);

        /// Dims an informational row without excluding it from navigation.
        ///
        /// @param index Row in display order.
        /// @param muted Whether the row is inapplicable.
        void SetMuted(std::size_t index, bool muted);

        /// Dispatches a button's page or callback.
        ///
        /// @param frontEnd Owner of the active page.
        /// @param button Selected entry.
        /// @return Whether the action was accepted, false for an empty action.
        static bool Activate(black::FrontEnd& frontEnd, const MenuButton& button);

        /// Follows the current destination of a non-list control.
        ///
        /// @param frontEnd Owner of the active page.
        /// @param action Destination or callback held by the control.
        /// @return Whether the action was accepted.
        static bool Activate(black::FrontEnd& frontEnd, const MenuAction& action);

        /// Builds the page and clamps the initial focus to its available rows.
        ///
        /// @param design Page content, positive row pitch, ruler design and animation choices.
        explicit MenuPageScene(const MenuPageDesign& design);

        /// Builds a menu with an explicit selector width.
        ///
        /// @param design Page layout and content.
        /// @param valueBoxWidth Width of the selector including both field insets.
        MenuPageScene(const MenuPageDesign& design, float valueBoxWidth);

        /// Builds a page that leaves room above its heading for the movie's introduction.
        ///
        /// @param design Page layout and content.
        /// @param boxWidth Selector width including insets.
        /// @param headingGap Space above the menu in scaled stage units.
        MenuPageScene(const MenuPageDesign& design, float boxWidth, float headingGap);

        /// Returns the interpolated Main frame, including the leave sequence.
        ///
        /// @return Current page animation frame.
        float GetMainFrame() const noexcept;

        /// Dispatches a mapped command through menu events and the page's handlers.
        ///
        /// @param frontEnd Current front end.
        /// @param command Input after pointing and wheel navigation.
        /// @param row Focused index in the page's list or grid.
        /// @param shortcut Optional footer action.
        void DispatchInput(black::FrontEnd& frontEnd, black::MenuInput command, std::optional<std::size_t> row, std::optional<std::size_t> shortcut = {});

        /// Refreshes labels, applies the current movie poses and advances the page clocks.
        ///
        /// @param time Frame timing from the scene stack.
        /// @param input Remaining mouse gestures after overlays.
        void Update(const scene::FrameTime& time, scene::SceneInput& input) override;
        /// Handles activation of a row.
        ///
        /// @param frontEnd Front end handling the action.
        /// @param row Zero-based focused row, or zero on an informational page without rows.
        /// @return True to play the selection sound, false for the error sound.
        virtual bool Confirm(black::FrontEnd& frontEnd, std::size_t row) = 0;

        /// Handles Back using the supplied front end.
        ///
        /// @return True if the page accepted Back, false by default for pages without a destination.
        virtual bool GoBack(black::FrontEnd&)
        {
            return false;
        }

        /// Reads the current selection.
        ///
        /// @return Zero-based focused row, or the row count when none can take focus.
        std::size_t GetFocus() const noexcept;

        /// @return The width between the row insets as the world preview opens.
        float GetValueWidth() const;

        /// Offers input to capture and adjustment handlers before ordinary navigation.
        ///
        /// @param frontEnd Live front end including the current command.
        /// @param input Command from the active keyboard, pad or pointer.
        /// @param shortcut Clicked command index following Select, Confirm and Back.
        /// @return True to consume the update including a frame without a directional press.
        virtual bool HandleInput([[maybe_unused]] black::FrontEnd& frontEnd, [[maybe_unused]] black::MenuInput input, [[maybe_unused]] std::optional<std::size_t> shortcut)
        {
            return false;
        }

        /// Picks a visible row or dispatches a footer click.
        ///
        /// @param gesture Latest page gesture.
        /// @param command Receives the equivalent menu command, if any.
        /// @return Optional shortcut position after the standard prompts.
        std::optional<std::size_t> PointAt(const Pointer& gesture, black::MenuInput& command);

        /// Leaves a multi-choice row's individual colors and scale to its child controls.
        /// @param index Displayed row.
        /// @return Content slot between the selector bars.
        scene::NodeID AddRowChoices(std::size_t index);

        /// Changes whether a row accepts focus, moving off a disabled selection.
        ///
        /// @param index Row in display order.
        /// @param available Whether the row is selectable.
        void SetAvailable(std::size_t index, bool available);

        /// Updates a value field and the availability of its entire row.
        ///
        /// @param index Displayed row.
        /// @param value Translated value, empty for a link.
        /// @param available Whether the row accepts input.
        /// @param adjustable Whether a click on the value can step it in either direction.
        void SetValue(std::size_t index, std::string value, bool available, bool adjustable = false);

        /// Opens the view of the paused world or keeps it open across a page transition.
        ///
        /// @param hold True when arriving from or leaving for another preview page.
        void SetWorldPreview(bool hold) noexcept;

        /// Shows an action's progress in its value column.
        /// @param index Display row.
        /// @param fraction Completed share, negative to restore the value caption.
        void SetProgress(std::size_t index, float fraction);

        /// Sets the visual availability of a footer command.
        ///
        /// @param index Prompt in the design's order.
        /// @param enabled True if the command accepts input.
        /// @param caption Replacement for a prompt with a dynamic, literal label.
        void SetPrompt(std::size_t index, bool enabled, std::string_view caption = {});
        /// @param index Position of a contextual prompt in the design.
        /// @param visible Whether to draw and accept clicks on this prompt.
        void SetPromptVisible(std::size_t index, bool visible);

    private:
        /// Caption resolved from the page's current language.
        struct Label
        {
            scene::NodeID Node;                                  ///< Text node whose caption is refreshed.
            MenuLabel::Source From = MenuLabel::Source::Literal; ///< Determines when and how the caption is resolved.
            std::string Key;                                     ///< Lookup key for a runtime or mod translation.
            GameStringText Game;                                 ///< Binding for a string supplied by the game.
            /// The texts' revision it was set at.
            std::optional<std::uint64_t> Revision;
            /// In the game's first font, not the menus'.
            bool Big = false;
        };

        /// Highlight and reveal state of one menu button.
        ///
        /// @note BkMenuButton's movieClip plays frames 1 through 10 toward white, stops and returns through
        ///       frames 11 to 19 before stopping on the first frame.
        struct Row
        {
            /// Across the rows, as the stack lays it out.
            scene::NodeID Node;
            /// Its clip, its label in it, which the highlight scales and colours.
            scene::NodeID Clip;
            /// Its flash, over it as it shows, where the selector's box would be on it.
            scene::NodeID Strip;
            scene::NodeID Caption;      ///< Text inside the left clip.
            scene::NodeID Right;        ///< Optional right-anchored value clip.
            scene::NodeID Value;        ///< Dynamic value inside Right.
            scene::NodeID Meter;        ///< Optional progress frame in the value column.
            scene::NodeID Completed;    ///< Filled part of the progress frame.
            bool Adjustable = false;    ///< Click the left or right half of the displayed value to step it.
            bool Available = true;      ///< Draw unavailable controls dimmed at either focus state.
            float Frame = 0.f;          ///< Fractional zero-based highlight frame.
            bool WholeHighlight = true; ///< A choice group highlights its selected point independently.
            bool Playing = false;       ///< Whether the highlight is advancing toward a stop.
        };

        /// Checks game strings every frame and refreshes runtime labels when translations change.
        void RefreshLabels();
        /// Applies the menu or heading font to every registered label.
        ///
        /// @return False until both fonts are available.
        bool SetFont();
        /// The rulers where Main's frame puts them, and the logo, rows and prompts with the ruler_ line 2.
        void ShowRulers();

        /// Lays out a two-column page around the widened opening between its rulers.
        ///
        /// @param left Resting left edge of the opening in stage units.
        /// @param right Resting right edge in stage units.
        /// @return Fraction of the transition to a live world preview.
        float ArrangePreview(float left, float right);
        /// Advances button clips and the selector scan to their next stops.
        ///
        /// @param frames Elapsed movie frames, including fractions.
        void Advance(float frames);
        /// The rows as their clips show them, as TextAnim shows them, scrolled to the focus.
        void ShowRows();

        /// Divides a value row according to measured content, rolling only overflowing text.
        ///
        /// @param row Pair of fields occupying one selector box.
        /// @param selected Whether this row can scroll.
        /// @param highlight Shared colour, opacity and scale of both fields.
        void ShowFields(const Row& row, bool selected, const scene::Transform& highlight);
        /// TextAnim's markers, around the rows shown, and the title where they trace it.
        void ShowMarkers();
        /// Appends a row to the shared scrolling and animation layout.
        ///
        /// @param label Left caption.
        /// @param value Optional initial value for a second field.
        /// @param boxWidth Selector span, also used for the reveal strip.
        void AddRow(const MenuLabel& label, const MenuLabel* value, float boxWidth);

        /// The title as TextAnim shows it, and its flash.
        void ShowTitle();
        /// Computes the number of rows that fit after layout.
        ///
        /// @return Available whole rows, at least one for a nonempty list and capped by its length.
        std::size_t GetRowsShown() const;
        /// The selector as Main's frame and the focused row put it.
        void ShowSelector();
        /// Synchronizes scrolling and selector motion to the focused row's highlight.
        ///
        /// @note BkMenuList's InterpSelector uses the current frame divided by the tenth frame.
        /// @return Fraction toward the destination, one when the highlight has settled. Requires a focused row.
        float GetGlide() const noexcept;
        /// Moves directly to one enabled slot.
        ///
        /// @param index Target row.
        /// @param sound Whether this move resulted from user input.
        void SelectRow(std::size_t index, bool sound);

        /// Wraps focus, plays the scan and starts gliding from the current position.
        ///
        /// @param step Signed row step, normally -1 or 1.
        /// @param sound Whether this move resulted from user input.
        void Move(std::ptrdiff_t step, bool sound = true);
        /// Runs BkMenuButton's HighLight transition toward white.
        ///
        /// @param row Newly focused row.
        static void Highlight(Row& row) noexcept;
        /// Runs BkMenuButton's UnHighLight transition toward the resting colour.
        ///
        /// @param row Previously focused row.
        static void Unhighlight(Row& row) noexcept;

        std::size_t focus = 0; ///< Zero-based selection, or rows.size() when no row is selectable.

        /// A ruler's holder, standing at its side of the window at rest, and how far across it stands from the
        /// ruler's point there.
        struct RulerHolder
        {
            scene::NodeID Holder; ///< Node translated with the corresponding ruler.
            float Across = 0.f;   ///< Horizontal offset between the ruler origin and the holder at rest.
        };

        std::vector<scene::NodeID> prompts; ///< Footer prompt groups.
        float focusedSeconds = 0.f;         ///< Elapsed time for scrolling a long focused caption.
        std::vector<Label> labels;          ///< Text bindings retained for font and language changes.
        std::vector<Row> rows;              ///< Highlight state in menu order.
        /// The Rolling number& bar's, then the ruler_ line 2's.
        std::array<RulerHolder, 2> rulers;
        /// The menu and the prompts, which the ruler_ line 2 carries.
        scene::NodeID page;
        /// Clip limiting the list to the visible rows.
        scene::NodeID rowsView;
        scene::NodeID rowsNode; ///< Scrolling container shared by the rows and selector.
        /// The rows themselves, over the selector.
        scene::NodeID rowList;
        scene::NodeID markers; ///< Overlay aligned to the menu for tracing the visible area.
        /// The one along the box's top and left, then the one down its right and along its bottom.
        std::array<scene::NodeID, 2> markerNodes;
        /// Each marker's sweep across and down, from its path in the movie.
        std::array<std::array<animation::MenuSweepAxis, 2>, 2> sweeps;
        /// The first row shown.
        std::size_t firstRow = 0;
        /// Scroll offset when focus last moved, empty before initial placement.
        std::optional<float> scrollFrom;
        float scroll = 0.f;     ///< Current vertical movement of the row container.
        scene::NodeID selector; ///< Highlight spanning from the rail to the display edge.
        /// Selector offset at the last focus change, corresponding to BkMenuList's mSelectorPrevY, empty before
        /// first placement.
        std::optional<float> selectorFrom;
        float selectorTop = 0.f; ///< Current vertical position in the scrolling list.
        /// Frame of the selector's focus-change flash.
        float scan = 0.f;
        bool scanning = false; ///< Whether the selector flash clock is advancing.
        bool hasFont = false;  ///< Whether all labels received their game fonts.
        float rowPitch;        ///< Vertical distance between consecutive row origins.
        MenuTextAnim textAnim; ///< Caption and row reveal sequence.
        /// Optional title text beneath the logo.
        Heading title;
        MenuRulers rulerMotion; ///< Source timeline for the ruler movement.
        /// Motion of the aperture on pages with a live preview.
        enum class Preview : std::uint8_t
        {
            None,       ///< Ordinary movie layout.
            Transition, ///< Widen on entry and narrow on return.
            Hold        ///< Keep the view stable as the page changes.
        };

        Preview preview = Preview::None; ///< Current movement of the preview window.
        bool markersTraceTitle;          ///< Whether marker bounds include the title flash.
        /// Milliseconds of the movie played since it opened, or since it was let go.
        float played = 0.f;
        /// TextAnim's frame, which plays on from the page's start, let go or not.
        float textFrame = 0.f;
        float frameStep = 0.f;    ///< Fractional Main frames elapsed during this update.
        bool openSounded = false; ///< Whether the delayed expansion sound has already played.
        bool released = false;    ///< Whether Main is playing its closing frames.
    };
}
