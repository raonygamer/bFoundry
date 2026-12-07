#pragma once

#include "MovieStage.hpp"

#include <foundry/ui/PageScene.hpp>
#include <foundry/ui/animation/MenuSweepAxis.hpp>
#include <foundry/ui/screens/TitleMenu.hpp>

#include <bjit/Memory.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace foundry::events
{
    class EventBus;
}

namespace foundry::ui::screens
{
    // The title menu, in place of the front end's blacktitlemenu and blacktitlemenu2 movies:
    // the logo, a row per button, the set the movie had, which mods change as it is made
    // (TitleMenuBuilding), and the SELECT and CONFIRM prompts, laid out in a column on the
    // movie's stage, which UI SCALE sizes. It asks for the front end's second film, looped,
    // and the attract mode; Up and Down move through the buttons, wrapping, Confirm does
    // what the focused one does, and the front end handles the pages they open. See
    // docs/front-end-pages.md.
    class TitleMenuScene final : public PageScene
    {
    public:
        // The front end's names for the movies, in their container.
        static constexpr std::string_view ContinueMovie = "blacktitlemenu";
        static constexpr std::string_view NewProfileMovie = "blacktitlemenu2";

        // Publishes TitleMenuBuilding with the set's buttons, then makes the menu of what
        // the handlers leave.
        static std::unique_ptr<PageScene> make(events::EventBus& events, TitleMenuSet set);

        // logo is the Direct3D header of the common movie's texture page, or 0, where the
        // logo is left out.
        TitleMenuScene(std::vector<MenuButton> buttons, std::size_t focus, bjit::Address logo);

        void prepare(fixes::layout::FrontEnd& frontEnd) override;
        void frontEndUpdate(fixes::layout::FrontEnd& frontEnd) override;
        bool release() override;
        bool playedOut() const override;

    protected:
        void update(const scene::FrameTime& time, scene::SceneInput& input) override;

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

        void addLabel(scene::NodeID node, const MenuLabel& label);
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
        // TextAnim's markers, around the rows shown.
        void showMarkers();
        // How many rows the view shows, once laid out.
        std::size_t rowsShown() const;
        // The selector as Main's frame and the focused row put it.
        void showSelector();
        // How far the selector and the rows' scroll have glided to the focus, 0 to 1: by the
        // focused row's clip, over its 10th frame (InterpSelector), whole once it is there.
        float glide() const noexcept;
        // Moves the focus by step, wrapping.
        void move(std::ptrdiff_t step);
        // Does what the focused button does: whether it acted.
        bool confirm(fixes::layout::FrontEnd& frontEnd);
        // BkMenuButton's HighLight and UnHighLight: plays row's clip toward white or back.
        static void highlight(Row& row) noexcept;
        static void unhighlight(Row& row) noexcept;

        std::vector<MenuButton> m_Buttons;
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
        // What shows of the rows, and the rows, moved up as they scroll.
        scene::NodeID m_RowsView;
        scene::NodeID m_RowsNode;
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
        // Milliseconds of the movie played since it opened, or since it was let go.
        float m_Played = 0.f;
        // TextAnim's frame, which plays on from the page's start, let go or not.
        float m_TextFrame = 0.f;
        bool m_OpenSounded = false;
        bool m_Released = false;
    };
}
