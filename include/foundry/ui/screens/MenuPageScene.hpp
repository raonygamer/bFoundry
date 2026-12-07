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
    // A prompt a menu page shows at its foot: a button's glyph, as the device in use shows it,
    // and what the button does.
    struct FOUNDRY_API MenuPrompt
    {
        scene::ButtonPromptBlueprint Button;
        MenuLabel Label;
    };

    // Whose Main moves a menu page's rulers: the front end's title menus' (FEMain's), the
    // in-game menus' (InGameOn's), which bring them in less far and rest them further right,
    // or the options' (FEMain's optionsmenuxbox), which move them nearly as InGameOn's do.
    enum class MenuRulers
    {
        FrontEnd,
        InGame,
        Options
    };

    // Which of the movies' TextAnim brings a menu page's heading and rows in: none, which
    // shows them at once, the title menus', which shows the rows, each with its flash, and
    // traces them with its markers, or the options', which shows the title first, under its
    // flash, then the rows a little later, its markers' paths running around one box.
    enum class MenuTextAnim
    {
        None,
        TitleMenu,
        Options
    };

    // What a menu page shows, right of its ruler, top to bottom: the game's logo, a title, a
    // text, its rows, of which Focus is focused as it opens, and, at its foot, its prompts;
    // and how: the title's field, the rows' pitch, which TextAnim brings them in, the ruler on
    // the left and whose Main moves the rulers.
    struct FOUNDRY_API MenuPageDesign
    {
        // The logo, 192 by 24 (common's at 0.75, Core's at 1.5).
        bool Logo = true;
        // In the game's first font ("ITC Machine Std"), white, in the movie's title field,
        // where set; the logo's letters line up with it.
        std::optional<MenuLabel> Title;
        // The title's field: across, the movie's; down, to what follows it, which the movies'
        // fields overlap (confirmwarning's by default).
        scene::Point TitleField = { 238.f, 60.6f };
        // In the menus' font, white, in the movie's message field, where set; the rows under
        // the field, however many lines it fills.
        std::optional<MenuLabel> Body;
        std::vector<MenuLabel> Rows;
        std::size_t Focus = 0;
        // 23 by default, a little closer than the movies' 25 (30 on the confirmation's).
        float RowPitch = 23.f;
        MenuTextAnim TextAnim = MenuTextAnim::TitleMenu;
        // Whether TextAnim's markers trace the title with the rows, as the options' do; by
        // default, the rows alone.
        bool MarkersTraceTitle = false;
        scene::RulerType LeftRuler = scene::RulerType::RollingBar;
        MenuRulers Rulers = MenuRulers::FrontEnd;
        std::vector<MenuPrompt> Prompts;
    };

    // The front end's menu pages, as the movies built on Main and TextAnim draw them (the
    // title menus, the options and the confirmations): the rulers, which come in, part and go
    // back out with Main's frames, and, right of the ruler_ line 2, which carries it, the
    // page: the heading and the rows from the top, growing down, and the prompts from the
    // bottom, growing up, the rows scrolling where more than fit. The selector stands on the
    // focused row, gliding to it as the focus moves; TextAnim shows the title under its flash
    // and the rows with theirs, and traces them with its markers. Up and Down move the focus, wrapping;
    // Confirm and Back are the page's. See docs/front-end-pages.md.
    class FOUNDRY_API MenuPageScene : public PageScene
    {
    public:
        void prepare(fixes::layout::FrontEnd& frontEnd) override;
        void frontEndUpdate(fixes::layout::FrontEnd& frontEnd) override;
        bool release() override;
        bool playedOut() const override;

    protected:
        explicit MenuPageScene(const MenuPageDesign& design);

        void update(const scene::FrameTime& time, scene::SceneInput& input) override;
        // Confirm on row: whether it acted, which its sound says.
        virtual bool confirm(fixes::layout::FrontEnd& frontEnd, std::size_t row) = 0;

        // Back: whether it acted, which its sound says. A page with nowhere to go back to
        // does nothing.
        virtual bool goBack(fixes::layout::FrontEnd&)
        {
            return false;
        }

        // The row focused.
        std::size_t focus() const noexcept;

    private:
        // A text the screen shows, as its label says: a game string asked again each frame,
        // a runtime or mod text set again as the texts change, or text as it is.
        struct Label
        {
            scene::NodeID Node;
            MenuLabel::Source From = MenuLabel::Source::Literal;
            std::string Key;
            GameStringText Game;
            // The texts' revision it was set at.
            std::optional<std::uint64_t> Revision;
            // In the game's first font, not the menus'.
            bool Big = false;
        };

        // A button's row, and its clip's frame (BkMenuButton's movieClip, 19 frames): its
        // highlight plays from its first to its 10th, where it stops, white; let go, from its
        // 11th back to its first, where it stops again.
        struct Row
        {
            // Across the rows, as the stack lays it out.
            scene::NodeID Node;
            // Its clip, its label in it, which the highlight scales and colours.
            scene::NodeID Clip;
            // Its flash, over it as it shows, where the selector's box would be on it.
            scene::NodeID Strip;
            float Frame = 0.f;
            bool Playing = false;
        };

        void addLabel(scene::NodeID node, const MenuLabel& label, bool big = false);
        void refreshLabels();
        // The game's font for the texts, set as soon as the game has it.
        bool setFont();
        // The rulers where Main's frame puts them, and the logo, rows and prompts with the
        // ruler_ line 2.
        void showRulers();
        // Plays the rows' clips and the Scan by frames of the movie.
        void advance(float frames);
        // The rows as their clips show them, as TextAnim shows them, scrolled to the focus.
        void showRows();
        // TextAnim's markers, around the rows shown, and the title where they trace it.
        void showMarkers();
        // The title as TextAnim shows it, and its flash.
        void showTitle();
        // How many rows the view shows, once laid out.
        std::size_t rowsShown() const;
        // The selector as Main's frame and the focused row put it.
        void showSelector();
        // How far the selector and the rows' scroll have glided to the focus, 0 to 1: by the
        // focused row's clip, over its 10th frame (InterpSelector), whole once it is there.
        float glide() const noexcept;
        // Moves the focus by step, wrapping.
        void move(std::ptrdiff_t step);
        // BkMenuButton's HighLight and UnHighLight: plays row's clip toward white or back.
        static void highlight(Row& row) noexcept;
        static void unhighlight(Row& row) noexcept;

        std::size_t m_Focus = 0;

        // A ruler's holder, standing at its side of the window at rest, and how far across it
        // stands from the ruler's point there.
        struct Ruler
        {
            scene::NodeID Holder;
            float Across = 0.f;
        };

        std::vector<Label> m_Labels;
        std::vector<Row> m_Rows;
        // The Rolling number& bar's, then the ruler_ line 2's.
        std::array<Ruler, 2> m_Rulers;
        // The menu and the prompts, which the ruler_ line 2 carries.
        scene::NodeID m_Page;
        // What shows of the rows, and what moves up as they scroll.
        scene::NodeID m_RowsView;
        scene::NodeID m_RowsNode;
        // The rows themselves, over the selector.
        scene::NodeID m_RowList;
        scene::NodeID m_Markers;
        // The one along the box's top and left, then the one down its right and along its
        // bottom.
        std::array<scene::NodeID, 2> m_MarkerNodes;
        // Each marker's sweep across and down, from its path in the movie.
        std::array<std::array<animation::MenuSweepAxis, 2>, 2> m_Sweeps;
        // The first row shown.
        std::size_t m_FirstRow = 0;
        // Where the rows' scroll glides from, once placed: where it stood as the focus last
        // moved; and where it stands.
        std::optional<float> m_ScrollFrom;
        float m_Scroll = 0.f;
        scene::NodeID m_Selector;
        // Where the selector glides from, down the rows, once placed: where it stood as the
        // focus last moved (BkMenuList's mSelectorPrevY).
        std::optional<float> m_SelectorFrom;
        float m_SelectorTop = 0.f;
        // The Scan's frame, and whether it plays.
        float m_Scan = 0.f;
        bool m_Scanning = false;
        bool m_HasFont = false;
        float m_RowPitch;
        MenuTextAnim m_TextAnim;
        // The title, where there is one, and its flash over it: the box and the squares that
        // sweep across it.
        scene::NodeID m_Title;
        scene::NodeID m_TitleFlash;
        scene::NodeID m_FlashBox;
        std::array<scene::NodeID, 5> m_FlashSquares;
        MenuRulers m_RulerMotion;
        bool m_MarkersTraceTitle;
        // Milliseconds of the movie played since it opened, or since it was let go.
        float m_Played = 0.f;
        // TextAnim's frame, which plays on from the page's start, let go or not.
        float m_TextFrame = 0.f;
        bool m_OpenSounded = false;
        bool m_Released = false;
    };
}
